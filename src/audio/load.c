#ifndef VERSION_SH
#include <ultra64.h>
#include <PR/os.h>
#include <stddef.h>
#include "small_data.h"

#include "boot/dma_async.h"
#include "data.h"
#include "external.h"
#include "options_output.h"
#include "heap.h"
#include "load.h"
#include "seqplayer.h"
#include "game/puppyprint.h"
#include "game/profiling.h"

// Lifetimes in audio updates: keep freshly fetched samples through their consumers.
#define SAMPLE_DMA_TTL_SHORT 2
#define SAMPLE_DMA_TTL_LONG 60

struct SharedDma {
    /*0x0*/ u8 *buffer;       // target, points to pre-allocated buffer
    /*0x4*/ uintptr_t source; // device address
    /*0x8*/ u32 bufSize;   // size of buffer (converted from u16 for intentional padding to size 0x10)
    /*0xC*/ u8 reuseIndex; // position in sSampleDmaReuseQueue1/2, if ttl == 0
    /*   */                // u8 pad[3];
}; // size = 0x10

// EU only
void port_eu_init(void);

ALIGNED16 u32 dmaTempBuffer[4];

struct Note *gNotes;

struct SequencePlayer gSequencePlayers[SEQUENCE_PLAYERS];
struct SequenceChannel gSequenceChannels[SEQUENCE_CHANNELS];
struct SequenceChannelLayer gSequenceLayers[SEQUENCE_LAYERS];

struct SequenceChannel gSequenceChannelNone;
struct AudioListItem gLayerFreeList;
struct NotePool gNoteFreeLists;

OSMesgQueue gCurrAudioFrameDmaQueue;
OSMesg gCurrAudioFrameDmaMesgBufs[AUDIO_FRAME_DMA_QUEUE_SIZE];
OSIoMesg gCurrAudioFrameDmaIoMesgBufs[AUDIO_FRAME_DMA_QUEUE_SIZE];

OSMesgQueue gAudioDmaMesgQueue;
OSMesg gAudioDmaMesg;
OSIoMesg gAudioDmaIoMesg;

struct SharedDma sSampleDmas[MAX_SIMULTANEOUS_NOTES * 4];
u8 sSampleTTLs[MAX_SIMULTANEOUS_NOTES * 4];
u32 gSampleDmaNumListItems; // sh: 0x803503D4
u32 sSampleDmaListSize1;    // sh: 0x803503D8

// Circular buffer of DMAs with ttl = 0. tail <= head, wrapping around mod 256.
u8 sSampleDmaReuseQueue1[256];
u8 sSampleDmaReuseQueue2[256];
u8 sSampleDmaReuseQueueTail1;
u8 sSampleDmaReuseQueueTail2;
u8 sSampleDmaReuseQueueHead1; // sh: 0x803505E2
u8 sSampleDmaReuseQueueHead2; // sh: 0x803505E3

// bss correct up to here

ALSeqFile *gSeqFileHeader;
ALSeqFile *gAlCtlHeader;
ALSeqFile *gAlTbl;
u8 *gAlBankSets;
u16 gSequenceCount;

struct CtlEntry *gCtlEntries; // sh: 0x803505F8

#if defined(VERSION_EU)
u32 padEuBss1;
struct AudioBufferParametersEU gAudioBufferParameters;
#elif defined(VERSION_US) || defined(VERSION_JP)
s32 gAiFrequency;
f32 gAiFrequencyScale;
#endif

s32 gMaxAudioCmds;
s32 gMaxSimultaneousNotes;

#if defined(VERSION_EU)
s16 gTempoInternalToExternal;
#else
s32 gSamplesPerFrameTarget;
s32 gMinAiBufferLength;

s16 gTempoInternalToExternal;

s8 gAudioUpdatesPerFrame;
#endif

s8 gSoundMode GP_DATA(gSoundMode) = SOUND_MODE_STEREO;

#if defined(VERSION_EU)
s8 gAudioUpdatesPerFrame;
#endif

extern u64 gAudioGlobalsStartMarker;
extern u64 gAudioGlobalsEndMarker;

extern u8 gSoundDataADSR[]; // sound_data.ctl
extern u8 gSoundDataRaw[];  // sound_data.tbl
extern u8 gMusicData[];     // sequences.s
extern u8 gBankSetsData[];  // bank_sets.s

ALSeqFile *get_audio_file_header(s32 poolIdx);

/**
 * Performs an immediate DMA copy
 */
void audio_dma_copy_immediate(uintptr_t devAddr, void *vAddr, size_t nbytes) {
    eu_stubbed_printf_3("Romcopy %x -> %x ,size %x\n", devAddr, vAddr, nbytes);
    osInvalDCache(vAddr, nbytes);
    dma_submit(&gAudioDmaIoMesg, OS_MESG_PRI_HIGH, OS_READ, devAddr, vAddr, nbytes,
               &gAudioDmaMesgQueue);
    osRecvMesg(&gAudioDmaMesgQueue, NULL, OS_MESG_BLOCK);
    eu_stubbed_printf_0("Romcopyend\n");
}

#ifdef VERSION_EU
u8 audioString34[] = "CAUTION:WAVE CACHE FULL %d";
u8 audioString35[] = "BASE %x %x\n";
u8 audioString36[] = "LOAD %x %x %x\n";
u8 audioString37[] = "INSTTOP    %x\n";
u8 audioString38[] = "INSTMAP[0] %x\n";
u8 audioString39[] = "already flags %d\n";
u8 audioString40[] = "already flags %d\n";
u8 audioString41[] = "ERR:SLOW BANK DMA BUSY\n";
u8 audioString42[] = "ERR:SLOW DMA BUSY\n";
u8 audioString43[] = "Check %d  bank %d\n";
u8 audioString44[] = "Cache Check\n";
u8 audioString45[] = "NO BANK ERROR\n";
u8 audioString46[] = "BANK %d LOADING START\n";
u8 audioString47[] = "BANK %d LOAD MISS (NO MEMORY)!\n";
u8 audioString48[] = "BANK %d ALREADY CACHED\n";
u8 audioString49[] = "BANK LOAD MISS! FOR %d\n";
#endif

/**
 * Queue a normal-priority DMA. The caller owns the completion queue.
 */
void audio_dma_copy_async(uintptr_t devAddr, void *vAddr, size_t nbytes, OSMesgQueue *queue,
                          OSIoMesg *mesg) {
    osInvalDCache(vAddr, nbytes);
    dma_submit(mesg, OS_MESG_PRI_NORMAL, OS_READ, devAddr, vAddr, nbytes, queue);
}

/**
 * Performs a partial asynchronous (normal priority) DMA copy. This is limited
 * to 0x1000 bytes transfer at once.
 */
void audio_dma_partial_copy_async(uintptr_t *devAddr, u8 **vAddr, ssize_t *remaining,
                                  OSMesgQueue *queue, OSIoMesg *mesg) {
    ssize_t transfer = MIN(*remaining, 0x1000);
    osInvalDCache(*vAddr, transfer);
    dma_submit(mesg, OS_MESG_PRI_NORMAL, OS_READ, *devAddr, *vAddr, transfer, queue);
    *remaining -= transfer;
    *devAddr += transfer;
    *vAddr += transfer;
}

void decrease_sample_dma_ttls() {
    u32 i;

    for (i = 0; i < sSampleDmaListSize1; i++) {
        if (sSampleTTLs[i] != 0) {
            sSampleTTLs[i]--;
            if (sSampleTTLs[i] == 0) {
                sSampleDmas[i].reuseIndex = sSampleDmaReuseQueueHead1;
                sSampleDmaReuseQueue1[sSampleDmaReuseQueueHead1++] = (u8) i;
            }
        }
    }

    for (i = sSampleDmaListSize1; i < gSampleDmaNumListItems; i++) {
        if (sSampleTTLs[i] != 0) {
            sSampleTTLs[i]--;
            if (sSampleTTLs[i] == 0) {
                sSampleDmas[i].reuseIndex = sSampleDmaReuseQueueHead2;
                sSampleDmaReuseQueue2[sSampleDmaReuseQueueHead2++] = (u8) i;
            }
        }
    }
}

void audio_wait_for_sample_dmas(void) {
    while (gCurrAudioFrameDmaCount > 0) {
        osRecvMesg(&gCurrAudioFrameDmaQueue, NULL, OS_MESG_BLOCK);
        gCurrAudioFrameDmaCount--;
    }
}

static void audio_wait_for_sample_dmas_profiled(void) {
    if (gCurrAudioFrameDmaCount == 0) {
        return;
    }
#ifdef USE_PROFILER
    u32 waitStart = profiler_audio_wait_started();
#endif
    audio_wait_for_sample_dmas();
#ifdef USE_PROFILER
    profiler_audio_waited(osGetCount() - waitStart);
#endif
}

static inline s32 sample_dma_covers(const struct SharedDma *dma, uintptr_t devAddr, u32 size) {
    return dma->source != 0 && devAddr >= dma->source && size <= dma->bufSize
           && devAddr - dma->source <= dma->bufSize - size;
}

void *dma_sample_data(uintptr_t devAddr, u32 size, s32 preferLongCache, u8 *dmaIndexRef) {
    s32 hasDma = FALSE;
    struct SharedDma *dma;
    uintptr_t dmaDevAddr;
    u32 transfer;
    u32 i;
    u32 dmaIndex;

    if (preferLongCache != 0 || *dmaIndexRef >= sSampleDmaListSize1) {
        for (i = sSampleDmaListSize1; i < gSampleDmaNumListItems; i++) {
            dma = &sSampleDmas[i];
            if (sample_dma_covers(dma, devAddr, size)) {
                // We already have a DMA request for this memory range.
                if (sSampleTTLs[i] == 0 && sSampleDmaReuseQueueTail2 != sSampleDmaReuseQueueHead2) {
                    // Move the DMA out of the reuse queue, by swapping it with the
                    // tail, and then incrementing the tail.
                    if (dma->reuseIndex != sSampleDmaReuseQueueTail2) {
                        sSampleDmaReuseQueue2[dma->reuseIndex] =
                            sSampleDmaReuseQueue2[sSampleDmaReuseQueueTail2];
                        sSampleDmas[sSampleDmaReuseQueue2[sSampleDmaReuseQueueTail2]].reuseIndex =
                            dma->reuseIndex;
                    }
                    sSampleDmaReuseQueueTail2++;
                }
                sSampleTTLs[i] = SAMPLE_DMA_TTL_LONG;
                *dmaIndexRef = (u8) i;
                return (devAddr - dma->source) + dma->buffer;
            }
        }

        if (sSampleDmaReuseQueueTail2 != sSampleDmaReuseQueueHead2 && preferLongCache != 0) {
            // Allocate a DMA from reuse queue 2. This queue can be empty, since
            // TTL 60 is pretty large.
            dmaIndex = sSampleDmaReuseQueue2[sSampleDmaReuseQueueTail2];
            sSampleDmaReuseQueueTail2++;
            dma = sSampleDmas + dmaIndex;
            sSampleTTLs[dmaIndex] = SAMPLE_DMA_TTL_SHORT;
            hasDma = TRUE;
        }
    } else {
        dmaIndex = *dmaIndexRef;
        if (!sample_dma_covers(&sSampleDmas[dmaIndex], devAddr, size)) {
            // A different voice may have fetched this range. An expired page
            // keeps its data until its slot is allocated again.
            for (dmaIndex = 0; dmaIndex < sSampleDmaListSize1; dmaIndex++) {
                if (sample_dma_covers(&sSampleDmas[dmaIndex], devAddr, size)) {
                    break;
                }
            }
        }
        if (dmaIndex < sSampleDmaListSize1) {
            dma = &sSampleDmas[dmaIndex];
            if (sSampleTTLs[dmaIndex] == 0) {
                // Move the DMA out of the reuse queue, by swapping it with the
                // tail, and then incrementing the tail.
                if (dma->reuseIndex != sSampleDmaReuseQueueTail1) {
                    sSampleDmaReuseQueue1[dma->reuseIndex] =
                        sSampleDmaReuseQueue1[sSampleDmaReuseQueueTail1];
                    sSampleDmas[sSampleDmaReuseQueue1[sSampleDmaReuseQueueTail1]].reuseIndex =
                        dma->reuseIndex;
                }
                sSampleDmaReuseQueueTail1++;
            }
            sSampleTTLs[dmaIndex] = SAMPLE_DMA_TTL_SHORT;
            *dmaIndexRef = (u8) dmaIndex;
            return dma->buffer + (devAddr - dma->source);
        }
    }

    if (!hasDma) {
#ifdef VERSION_US
        if (sSampleDmaReuseQueueTail1 != sSampleDmaReuseQueueHead1) {
            dmaIndex = sSampleDmaReuseQueue1[sSampleDmaReuseQueueTail1++];
        } else if (sSampleDmaReuseQueueTail2 != sSampleDmaReuseQueueHead2) {
            // Borrow an idle long slot without replacing an in-flight sample.
            dmaIndex = sSampleDmaReuseQueue2[sSampleDmaReuseQueueTail2++];
        } else {
            return NULL;
        }
#else
        dmaIndex = sSampleDmaReuseQueue1[sSampleDmaReuseQueueTail1++];
#endif
        dma = sSampleDmas + dmaIndex;
        sSampleTTLs[dmaIndex] = SAMPLE_DMA_TTL_SHORT;
    }

    transfer = dma->bufSize;
    dmaDevAddr = devAddr & ~0xF;
    dma->source = dmaDevAddr;
#ifdef VERSION_US // HACKERSM64_DO: Is there a reason this only exists in US?
    osInvalDCache(dma->buffer, transfer);
#endif
    if (gCurrAudioFrameDmaCount == AUDIO_FRAME_DMA_QUEUE_SIZE) {
        audio_wait_for_sample_dmas_profiled();
    }
    // Only accepted transfers have a completion to wait for. Retry a busy PI queue.
    while (osPiStartDma(&gCurrAudioFrameDmaIoMesgBufs[gCurrAudioFrameDmaCount], OS_MESG_PRI_NORMAL,
                        OS_READ, dmaDevAddr, dma->buffer, transfer, &gCurrAudioFrameDmaQueue)
           != 0) {
        audio_wait_for_sample_dmas_profiled();
    }
    gCurrAudioFrameDmaCount++;
    *dmaIndexRef = dmaIndex;
    return (devAddr - dmaDevAddr) + dma->buffer;
}

void init_sample_dma_buffers() {
    s32 i;
    s32 sDmaBufSize;

    sDmaBufSize = DMA_BUF_SIZE_0;

#if defined(VERSION_EU)
    for (i = 0; i < gMaxSimultaneousNotes * 3 * gAudioBufferParameters.presetUnk4; i++) {
#else
    for (i = 0; i < gMaxSimultaneousNotes * SHORT_SAMPLE_DMA_SLOTS_PER_NOTE; i++) {
#endif
        sSampleDmas[gSampleDmaNumListItems].buffer = soundAlloc(&gNotesAndBuffersPool, sDmaBufSize);
        if (sSampleDmas[gSampleDmaNumListItems].buffer == NULL) {
            break;
        }
        sSampleDmas[gSampleDmaNumListItems].bufSize = sDmaBufSize;
        sSampleDmas[gSampleDmaNumListItems].source = 0;
        sSampleTTLs[gSampleDmaNumListItems] = 0;
        gSampleDmaNumListItems++;
    }

    for (i = 0; (u32) i < gSampleDmaNumListItems; i++) {
        sSampleDmaReuseQueue1[i] = (u8) i;
        sSampleDmas[i].reuseIndex = (u8) i;
    }

    for (i = gSampleDmaNumListItems; i < ARRAY_COUNT(sSampleDmaReuseQueue1); i++) {
        sSampleDmaReuseQueue1[i] = 0;
    }

    sSampleDmaReuseQueueTail1 = 0;
    sSampleDmaReuseQueueHead1 = (u8) gSampleDmaNumListItems;
    sSampleDmaListSize1 = gSampleDmaNumListItems;

    sDmaBufSize = DMA_BUF_SIZE_1;

    for (i = 0; i < gMaxSimultaneousNotes; i++) {
        sSampleDmas[gSampleDmaNumListItems].buffer = soundAlloc(&gNotesAndBuffersPool, sDmaBufSize);
        if (sSampleDmas[gSampleDmaNumListItems].buffer == NULL) {
            break;
        }
        sSampleDmas[gSampleDmaNumListItems].bufSize = sDmaBufSize;
        sSampleDmas[gSampleDmaNumListItems].source = 0;
        sSampleTTLs[gSampleDmaNumListItems] = 0;
        gSampleDmaNumListItems++;
    }

    for (i = sSampleDmaListSize1; (u32) i < gSampleDmaNumListItems; i++) {
        sSampleDmaReuseQueue2[i - sSampleDmaListSize1] = (u8) i;
        sSampleDmas[i].reuseIndex = (u8) (i - sSampleDmaListSize1);
    }

    // This probably meant to touch the range size1..size2 as well... but it
    // doesn't matter, since these values are never read anyway.
    for (i = gSampleDmaNumListItems; i < ARRAY_COUNT(sSampleDmaReuseQueue2); i++) {
        sSampleDmaReuseQueue2[i] = sSampleDmaListSize1;
    }

    sSampleDmaReuseQueueTail2 = 0;
    sSampleDmaReuseQueueHead2 = gSampleDmaNumListItems - sSampleDmaListSize1;
}

#if defined(VERSION_JP) || defined(VERSION_US)
// This function gets optimized out on US due to being static and never called
UNUSED static
#endif
    void
    patch_sound(UNUSED struct AudioBankSound *sound, UNUSED u8 *memBase, UNUSED u8 *offsetBase) {
    struct AudioBankSample *sample;
    void *patched;

#define PATCH(x, base) (patched = (void *) ((uintptr_t) (x) + (uintptr_t) base))

    if (sound->sample != NULL) {
        sample = sound->sample = PATCH(sound->sample, memBase);
        if (sample->loaded == 0) {
            sample->sampleAddr = PATCH(sample->sampleAddr, offsetBase);
            sample->loop = PATCH(sample->loop, memBase);
            sample->book = PATCH(sample->book, memBase);
            sample->loaded = 1;
        }
#if defined(VERSION_EU)
        else if (sample->loaded == 0x80) {
            PATCH(sample->sampleAddr, offsetBase);
            u8 *mem = soundAlloc(&gNotesAndBuffersPool,
                                 sample->sampleSize); // HACKERSM64_DO: Memory issue most likely!
            if (mem == NULL) {
                sample->sampleAddr = patched;
                sample->loaded = 1;
            } else {
                audio_dma_copy_immediate((uintptr_t) patched, mem, sample->sampleSize);
                sample->loaded = 0x81;
                sample->sampleAddr = mem;
            }
            sample->loop = PATCH(sample->loop, memBase);
            sample->book = PATCH(sample->book, memBase);
        }
#endif
    }

#undef PATCH
}

#ifdef VERSION_EU
#define PATCH_SOUND patch_sound
#else
// copt inline of the above
#define PATCH_SOUND(_sound, mem, offset)                                                               \
    {                                                                                                  \
        struct AudioBankSound *sound = _sound;                                                         \
        struct AudioBankSample *sample;                                                                \
        void *patched;                                                                                 \
        if ((*sound).sample != (void *) 0) {                                                           \
            patched = (void *) (((uintptr_t) (*sound).sample) + ((uintptr_t) ((u8 *) mem)));           \
            (*sound).sample = patched;                                                                 \
            sample = (*sound).sample;                                                                  \
            if ((*sample).loaded == 0) {                                                               \
                patched = (void *) (((uintptr_t) (*sample).sampleAddr) + ((uintptr_t) offset));        \
                (*sample).sampleAddr = patched;                                                        \
                patched = (void *) (((uintptr_t) (*sample).loop) + ((uintptr_t) ((u8 *) mem)));        \
                (*sample).loop = patched;                                                              \
                patched = (void *) (((uintptr_t) (*sample).book) + ((uintptr_t) ((u8 *) mem)));        \
                (*sample).book = patched;                                                              \
                (*sample).loaded = 1;                                                                  \
            }                                                                                          \
        }                                                                                              \
    }
#endif

// on US/JP this inlines patch_sound, using some -sopt compiler flag
void patch_audio_bank(struct AudioBank *mem, u8 *offset, u32 numInstruments, u32 numDrums) {
    struct Instrument *instrument;
    struct Instrument **itInstrs;
    struct Instrument **end;
    u32 i;
    void *patched;
    struct Drum *drum;

#define BASE_OFFSET_REAL(x, base) (void *) ((uintptr_t) (x) + (uintptr_t) base)
#define PATCH(x, base) (patched = BASE_OFFSET_REAL(x, base))
#define PATCH_MEM(x) x = PATCH(x, mem)

#define BASE_OFFSET(x, base) BASE_OFFSET_REAL(base, x)

    struct Drum **drums = mem->drums;
    u32 numDrums2 = numDrums;
    if (drums != NULL && numDrums2 > 0) {
        mem->drums = PATCH(drums, mem);
        for (i = 0; i < numDrums2; i++) {
            patched = mem->drums[i];
            if (patched != NULL) {
                drum = PATCH(patched, mem);
                mem->drums[i] = drum;
                if (!drum->loaded) {
                    patch_sound(&drum->sound, (u8 *) mem, offset);
                    patched = drum->envelope;
                    drum->envelope = BASE_OFFSET(mem, patched);
                    drum->loaded = TRUE;
                }
            }
        }
    }

#if defined(VERSION_JP) || defined(VERSION_US)
    if (numInstruments >= 1) {
#else
    if (numInstruments > 0) {
#endif
        itInstrs = mem->instruments;
        end = numInstruments + itInstrs;

        do {
            if (*itInstrs != NULL) {
                *itInstrs = BASE_OFFSET(*itInstrs, mem);
                instrument = *itInstrs;

                if (!instrument->loaded) {
                    PATCH_SOUND(&instrument->lowNotesSound, (u8 *) mem, offset);
                    PATCH_SOUND(&instrument->normalNotesSound, (u8 *) mem, offset);
                    PATCH_SOUND(&instrument->highNotesSound, (u8 *) mem, offset);
                    patched = instrument->envelope;
                    instrument->envelope = BASE_OFFSET(mem, patched);
                    instrument->loaded = TRUE;
                }
            }
            itInstrs++;
        } while (end != itInstrs);
    }
#undef PATCH_MEM
#undef PATCH
#undef BASE_OFFSET_REAL
#undef BASE_OFFSET
#undef PATCH_SOUND
}

// Preserve the engine's extra 15 bytes before rounding, including for aligned files.
// Bank DMAs read the four-word control header separately from the instrument data.
static u32 audio_file_dma_size(const ALSeqFile *file, s32 id) {
    return ALIGN16(file->seqArray[id].len + 15u);
}

// A NULL player requests a synchronous transfer. Otherwise the player owns
// the DMA queue and finishes patching the bank before interpreting its script.
static struct AudioBank *load_bank(u8 bankId, struct SequencePlayer *player) {
    if (gBankLoadStatus[bankId] == SOUND_LOAD_STATUS_IN_PROGRESS) {
        return NULL;
    }
    u32 bytes = audio_file_dma_size(gAlCtlHeader, bankId) - sizeof(dmaTempBuffer);
    u8 *header = gAlCtlHeader->seqArray[bankId].offset;
    u8 *data = header + sizeof(dmaTempBuffer);
    struct AudioBank *bank = alloc_bank_or_seq(&gBankLoadedPool, bytes, SOUND_POOL_EITHER, bankId);
    if (bank == NULL) {
        return NULL;
    }

    audio_dma_copy_immediate((uintptr_t) header, dmaTempBuffer, sizeof(dmaTempBuffer));
    u32 numInstruments = dmaTempBuffer[0];
    u32 numDrums = dmaTempBuffer[1];
    if (player == NULL) {
        audio_dma_copy_immediate((uintptr_t) data, bank, bytes);
        patch_audio_bank(bank, gAlTbl->seqArray[bankId].offset, numInstruments, numDrums);
        gCtlEntries[bankId].numInstruments = (u8) numInstruments;
        gCtlEntries[bankId].numDrums = (u8) numDrums;
        gCtlEntries[bankId].instruments = bank->instruments;
        gCtlEntries[bankId].drums = bank->drums;
        gBankLoadStatus[bankId] = SOUND_LOAD_STATUS_COMPLETE;
        return bank;
    }

    player->loadingBankId = bankId;
#ifdef VERSION_EU
    gCtlEntries[bankId].numInstruments = numInstruments;
    gCtlEntries[bankId].numDrums = numDrums;
    gCtlEntries[bankId].instruments = bank->instruments;
    gCtlEntries[bankId].drums = NULL;
#else
    player->loadingBankNumInstruments = numInstruments;
    player->loadingBankNumDrums = numDrums;
    player->loadingBank = bank;
#endif
    player->bankDmaCurrMemAddr = (u8 *) bank;
    player->bankDmaCurrDevAddr = (uintptr_t) data;
    player->bankDmaRemaining = bytes;
    OSMesgQueue *queue = &player->bankDmaMesgQueue;
    osCreateMesgQueue(queue, &player->bankDmaMesg, 1);
#if defined(VERSION_JP) || defined(VERSION_US)
    player->bankDmaMesg = NULL;
#endif
    player->bankDmaInProgress = TRUE;
    audio_dma_partial_copy_async(&player->bankDmaCurrDevAddr, &player->bankDmaCurrMemAddr,
                                 &player->bankDmaRemaining, queue, &player->bankDmaIoMesg);
    gBankLoadStatus[bankId] = SOUND_LOAD_STATUS_IN_PROGRESS;
    return bank;
}

static u8 *load_sequence_data(u32 seqId, struct SequencePlayer *player) {
    if (gSeqLoadStatus[seqId] == SOUND_LOAD_STATUS_IN_PROGRESS) {
        return NULL;
    }
    // Asynchronous requests still read the first 64 bytes synchronously.
    const u32 prefix = 0x40;
    u32 bytes = audio_file_dma_size(gSeqFileHeader, seqId);
    u8 *source = gSeqFileHeader->seqArray[seqId].offset;
    u8 *data = alloc_bank_or_seq(&gSeqLoadedPool, bytes, SOUND_POOL_EITHER, seqId);
    if (data == NULL) {
        return NULL;
    }
    if (player == NULL || bytes <= prefix) {
        audio_dma_copy_immediate((uintptr_t) source, data, bytes);
        gSeqLoadStatus[seqId] = SOUND_LOAD_STATUS_COMPLETE;
        return data;
    }

    audio_dma_copy_immediate((uintptr_t) source, data, prefix);
    OSMesgQueue *queue = &player->seqDmaMesgQueue;
    osCreateMesgQueue(queue, &player->seqDmaMesg, 1);
#if defined(VERSION_JP) || defined(VERSION_US)
    player->seqDmaMesg = NULL;
#endif
    player->seqDmaInProgress = TRUE;
    audio_dma_copy_async((uintptr_t) (source + prefix), data + prefix, bytes - prefix, queue,
                         &player->seqDmaIoMesg);
    gSeqLoadStatus[seqId] = SOUND_LOAD_STATUS_IN_PROGRESS;
    return data;
}

// Advance at most one transfer per update. Each bank chunk takes the whole
// update. The script can start as soon as its sequence transfer completes.
s32 audio_advance_player_dma(struct SequencePlayer *player) {
    if (player->bankDmaInProgress) {
#ifdef VERSION_EU
        s32 received = osRecvMesg(&player->bankDmaMesgQueue, NULL, OS_MESG_NOBLOCK) != -1;
#else
        s32 received = player->bankDmaMesg != NULL;
#endif
        if (!received) {
            return FALSE;
        }
        if (player->bankDmaRemaining != 0) {
#ifndef VERSION_EU
            osCreateMesgQueue(&player->bankDmaMesgQueue, &player->bankDmaMesg, 1);
            player->bankDmaMesg = NULL;
#endif
            audio_dma_partial_copy_async(&player->bankDmaCurrDevAddr, &player->bankDmaCurrMemAddr,
                                         &player->bankDmaRemaining, &player->bankDmaMesgQueue,
                                         &player->bankDmaIoMesg);
            return FALSE;
        }

        player->bankDmaInProgress = FALSE;
        u8 id = player->loadingBankId;
        struct CtlEntry *entry = &gCtlEntries[id];
#ifdef VERSION_EU
        struct AudioBank *bank =
            (struct AudioBank *) ((u8 *) entry->instruments - offsetof(struct AudioBank, instruments));
        patch_audio_bank(bank, gAlTbl->seqArray[id].offset, entry->numInstruments, entry->numDrums);
#else
        struct AudioBank *bank = player->loadingBank;
        patch_audio_bank(bank, gAlTbl->seqArray[id].offset, player->loadingBankNumInstruments,
                         player->loadingBankNumDrums);
        entry->numInstruments = player->loadingBankNumInstruments;
        entry->numDrums = player->loadingBankNumDrums;
        entry->instruments = bank->instruments;
#endif
        entry->drums = bank->drums;
        gBankLoadStatus[id] = SOUND_LOAD_STATUS_COMPLETE;
        return FALSE;
    }

#ifdef VERSION_EU
    s32 received = osRecvMesg(&player->seqDmaMesgQueue, NULL, OS_MESG_NOBLOCK) != -1;
#else
    s32 received = player->seqDmaMesg != NULL;
#endif
    if (!received) {
        return FALSE;
    }
    player->seqDmaInProgress = FALSE;
    gSeqLoadStatus[player->seqId] = SOUND_LOAD_STATUS_COMPLETE;
    return TRUE;
}

static inline s32 bank_is_loaded(u8 id) {
    return IS_BANK_LOAD_COMPLETE(id)
           && get_bank_or_seq(&gBankLoadedPool, SOUND_POOL_EITHER, id) != NULL;
}

// A player can have only one pending bank transfer. Lookups also update
// replacement order, so keep visiting the whole set when multiple banks are missing.
static s32 single_missing_bank(const u8 *banks, s32 count) {
    s32 missing = -1;
    s32 numMissing = 0;
    for (s32 i = 0; i < count; i++) {
        if (!bank_is_loaded(banks[i])) {
            missing = banks[i];
            numMissing++;
        }
    }
    return numMissing == 1 ? missing : -1;
}

static s32 load_sequence_banks(u32 seqId, struct SequencePlayer *player, u8 *defaultBank) {
    // assemble_sound.py writes a count followed by reversed IDs. The last ID
    // in storage is the sequence's default, regardless of which bank was missing.
    const u8 *banks = gAlBankSets + ((const u16 *) gAlBankSets)[seqId];
    s32 count = *banks++;
    if (count == 0) {
        return FALSE;
    }
    s32 missing = player != NULL ? single_missing_bank(banks, count) : -1;
    if (missing >= 0) {
        if (load_bank(missing, player) == NULL) {
            return FALSE;
        }
    } else {
        for (s32 i = 0; i < count; i++) {
            if (!bank_is_loaded(banks[i]) && load_bank(banks[i], NULL) == NULL) {
                return FALSE;
            }
        }
    }
    *defaultBank = banks[count - 1];
    return TRUE;
}

void preload_sequence(u32 seqId, u8 preloadMask) {
    if (seqId >= gSequenceCount) {
        return;
    }
    s32 loadLock = gAudioLoadLock;
    gAudioLoadLock = AUDIO_LOCK_LOADING;
    if (preloadMask & PRELOAD_BANKS) {
        u8 defaultBank;
        load_sequence_banks(seqId, NULL, &defaultBank);
    }
    if ((preloadMask & PRELOAD_SEQUENCE)
        && (!IS_SEQ_LOAD_COMPLETE(seqId)
            || get_bank_or_seq(&gSeqLoadedPool, SOUND_POOL_EITHER, seqId) == NULL)) {
        load_sequence_data(seqId, NULL);
    }
    gAudioLoadLock = loadLock;
}

static void load_sequence_internal(u32 player, u32 seqId, s32 loadAsync) {
    if (seqId >= gSequenceCount) {
        return;
    }
    struct SequencePlayer *seqPlayer = &gSequencePlayers[player];
    // Keep the completion queue and sequence ID paired until the transfer finishes.
    if (seqPlayer->bankDmaInProgress || seqPlayer->seqDmaInProgress
        || gSeqLoadStatus[seqId] == SOUND_LOAD_STATUS_IN_PROGRESS) {
        return;
    }
    struct SequencePlayer *dmaOwner = loadAsync ? seqPlayer : NULL;
    sequence_player_disable(seqPlayer);
    if (!load_sequence_banks(seqId, dmaOwner, &seqPlayer->defaultBank[0])) {
        return;
    }
    seqPlayer->seqId = seqId;
    u8 *sequenceData = get_bank_or_seq(&gSeqLoadedPool, SOUND_POOL_EITHER, seqId);
    if (sequenceData == NULL) {
        sequenceData = load_sequence_data(seqId, dmaOwner);
        if (sequenceData == NULL) {
            return;
        }
    }

    init_sequence_player(player);
    seqPlayer->scriptState.depth = 0;
    seqPlayer->delay = 0;
    seqPlayer->enabled = TRUE;
    seqPlayer->seqData = sequenceData;
    seqPlayer->scriptState.pc = sequenceData;
}

void load_sequence(u32 player, u32 seqId, s32 loadAsync) {
    s32 loadLock = gAudioLoadLock;
    if (!loadAsync) {
        gAudioLoadLock = AUDIO_LOCK_LOADING;
    }
    load_sequence_internal(player, seqId, loadAsync);
    if (!loadAsync) {
        gAudioLoadLock = loadLock;
    }
}

// (void) must be omitted from parameters to fix stack with -framepointer
void audio_init() {
    s32 i, /*j,*/ k;
    u32 size;
    void *data;

    gAudioLoadLock = AUDIO_LOCK_UNINITIALIZED;

#if defined(VERSION_JP) || defined(VERSION_US)
    s32 lim2 = gAudioHeapSize;
    for (i = 0; i <= lim2 / 8 - 1; i++) {
        ((u64 *) gAudioHeap)[i] = 0;
    }

#ifdef TARGET_N64
    // It seems boot.s doesn't clear the .bss area for audio, so do it here.
    i = 0;
    s32 lim3 = ((uintptr_t) &gAudioGlobalsEndMarker - (uintptr_t) &gAudioGlobalsStartMarker) / 8;
    u64 *ptr64 = &gAudioGlobalsStartMarker;
    for (k = lim3; k >= 0; k--) {
        ptr64[i] = 0;
        i++;
    }
#endif

#else
    for (i = 0; i < gAudioHeapSize / 8; i++) {
        ((u64 *) gAudioHeap)[i] = 0;
    }

#ifdef TARGET_N64
    // It seems boot.s doesn't clear the .bss area for audio, so do it here.
    s32 lim3 = ((uintptr_t) &gAudioGlobalsEndMarker - (uintptr_t) &gAudioGlobalsStartMarker) / 8;
    u64 *ptr64 = &gAudioGlobalsStartMarker;
    for (k = lim3; k >= 0; k--) {
        *ptr64++ = 0;
    }
#endif

    // D_EU_802298D0 = 20.03042f;
    D_EU_802298D0 = 16.713f;
    gRefreshRate = 60;
    port_eu_init();
#endif

#ifdef TARGET_N64
    eu_stubbed_printf_3("Clear Workarea %x -%x size %x \n", (uintptr_t) &gAudioGlobalsStartMarker,
                        (uintptr_t) &gAudioGlobalsEndMarker,
                        (uintptr_t) &gAudioGlobalsEndMarker - (uintptr_t) &gAudioGlobalsStartMarker);
#endif

    eu_stubbed_printf_1("AudioHeap is %x\n", gAudioHeapSize);

    for (i = 0; i < NUMAIBUFFERS; i++) {
        gAiBufferLengths[i] = 0xa0;
    }

#if defined(VERSION_JP) || defined(VERSION_US)
    audio_init_frame_tasks();
#else
    audio_options_output_reset();
#endif
    gAudioFrameCount = 0;
    gAudioTaskIndex = 0;
    gCurrAiBufferIndex = 0;
    gAudioTask = NULL;
    gAudioTasks[0].task.t.data_size = 0;
    gAudioTasks[1].task.t.data_size = 0;
    osCreateMesgQueue(&gAudioDmaMesgQueue, &gAudioDmaMesg, 1);
    osCreateMesgQueue(&gCurrAudioFrameDmaQueue, gCurrAudioFrameDmaMesgBufs,
                      ARRAY_COUNT(gCurrAudioFrameDmaMesgBufs));
    gCurrAudioFrameDmaCount = 0;
    gSampleDmaNumListItems = 0;

    sound_init_main_pools(gAudioInitPoolSize);

    bzero(&gAiBuffers, sizeof(gAiBuffers));
    for (i = 0; i < NUMAIBUFFERS; i++) {
        gAiBuffers[i] = soundAlloc(&gAudioInitPool, AIBUFFER_LEN);
    }

#if defined(VERSION_EU)
    gAudioResetPresetIdToLoad = 0;
    gAudioResetStatus = 1;
    audio_shut_down_and_reset_step();
#else
    audio_reset_session(0);
#endif

    // Not sure about these prints
    eu_stubbed_printf_1("Heap reset.Synth Change %x \n", 0);
    eu_stubbed_printf_3("Heap %x %x %x\n", 0, 0, 0);
    eu_stubbed_printf_0("Main Heap Initialize.\n");

    // Load headers for sounds and sequences
    gSeqFileHeader = (ALSeqFile *) dmaTempBuffer;
    data = gMusicData;
    audio_dma_copy_immediate((uintptr_t) data, gSeqFileHeader, 0x10);
    gSequenceCount = gSeqFileHeader->seqCount;
    size = gSequenceCount * sizeof(ALSeqData) + 4;
    size = ALIGN16(size);
    gSeqFileHeader = soundAlloc(&gAudioInitPool, size);
    audio_dma_copy_immediate((uintptr_t) data, gSeqFileHeader, size);
    alSeqFileNew(gSeqFileHeader, data);

    // Load header for CTL (instrument metadata)
    gAlCtlHeader = (ALSeqFile *) dmaTempBuffer;
    data = gSoundDataADSR;
    audio_dma_copy_immediate((uintptr_t) data, gAlCtlHeader, 0x10);
    size = gAlCtlHeader->seqCount * sizeof(ALSeqData) + 4;
    size = ALIGN16(size);
    gCtlEntries = soundAlloc(&gAudioInitPool, gAlCtlHeader->seqCount * sizeof(struct CtlEntry));
    gAlCtlHeader = soundAlloc(&gAudioInitPool, size);
    audio_dma_copy_immediate((uintptr_t) data, gAlCtlHeader, size);
    alSeqFileNew(gAlCtlHeader, data);

    // Load header for TBL (raw sound data)
    gAlTbl = (ALSeqFile *) dmaTempBuffer;
    audio_dma_copy_immediate((uintptr_t) data, gAlTbl, 0x10);
    size = gAlTbl->seqCount * sizeof(ALSeqData) + 4;
    size = ALIGN16(size);
    gAlTbl = soundAlloc(&gAudioInitPool, size);
    audio_dma_copy_immediate((uintptr_t) gSoundDataRaw, gAlTbl, size);
    alSeqFileNew(gAlTbl, gSoundDataRaw);

    // Load bank sets for each sequence
    gAlBankSets = soundAlloc(&gAudioInitPool, MAX_NUM_SOUNDBANKS * sizeof(s32));
    audio_dma_copy_immediate((uintptr_t) gBankSetsData, gAlBankSets, MAX_NUM_SOUNDBANKS * sizeof(s32));

    init_sequence_players();
    gAudioLoadLock = AUDIO_LOCK_NOT_LOADING;
    // Should probably contain the sizes of the data banks, but those aren't
    // easily accessible from here.
    osSyncPrintf("---------- Init Completed. ------------\n");
    osSyncPrintf(" Syndrv    :[%6d]\n", gSoundDataRaw - gSoundDataADSR); // gSoundDataADSR
#ifndef VERSION_SH
    osSyncPrintf(" Seqdrv    :[%6d]\n", gBankSetsData - gMusicData); // gMusicData
#else
    osSyncPrintf(" Seqdrv    :[%6d]\n", _assetsSegmentRomEnd - gMusicData); // gMusicData
#endif
    osSyncPrintf(" audiodata :[%6d]\n", gMusicData - gSoundDataRaw); // gSoundDataRaw
    osSyncPrintf("---------------------------------------\n");
}
#endif
