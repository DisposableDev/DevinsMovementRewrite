#include <ultra64.h>

#include "heap.h"
#include "data.h"
#include "load.h"
#include "synthesis.h"
#include "seqplayer.h"
#include "effects.h"
#include "external.h"
#include "game/emutest.h"
#include "game/main.h"
#include "game/puppyprint.h"
#include "game/debug.h"
#include "debugger/assert.h"
#include "string.h"

#if defined(VERSION_US) || defined(VERSION_JP)
#if !AUDIO_LINEAR_ENVELOPES
static void configure_volume_ramps(s32 target);
#endif

// At 50 Hz, 30 kHz leaves room for the 16-sample correction inside the
// 640-sample AI buffers. Both rates use four synthesis updates per retrace.
void audio_set_video_rate(s32 pal50) {
    gAiFrequency = osAiSetFrequency(pal50 ? 30000 : gAudioSessionSettings.frequency);
    gAiFrequencyScale = 32000.0f / (f32) gAiFrequency;
    gSamplesPerFrameTarget = ALIGN16(gAiFrequency / (pal50 ? 50 : 60));
    gMinAiBufferLength = gSamplesPerFrameTarget - 0x10;
    gAudioUpdatesPerFrame = gSamplesPerFrameTarget / 160 + 1;
#if !AUDIO_LINEAR_ENVELOPES
    configure_volume_ramps(gSamplesPerFrameTarget);
#endif
#ifdef VERSION_JP
    gTempoInternalToExternal = gAudioUpdatesPerFrame * (pal50 ? 3000 : 3600) / gTatumsPerBeat;
#else
    // Use the PAL retrace duration for music while gameplay stays frame-based.
    f32 retraceMs = pal50 ? 1000.0f / get_vi_refresh_rate() : 16.713f;
    gTempoInternalToExternal = (u32) (gAudioUpdatesPerFrame * 2880000.0f / gTatumsPerBeat / retraceMs);
#endif
}
#endif

struct PoolSplit {
    u32 wantSeq;
    u32 wantBank;
    u32 wantUnused;
    u32 wantCustom;
}; // size = 0x10

struct PoolSplit2 {
    u32 wantPersistent;
    u32 wantTemporary;
}; // size = 0x8

#if defined(VERSION_JP) || defined(VERSION_US)
s16 gVolume;
s8 gReverbDownsampleRate;
#endif

struct SoundAllocPool gAudioSessionPool;
struct SoundAllocPool gAudioInitPool;
struct SoundAllocPool gNotesAndBuffersPool;
u8 sAudioHeapPad[0x20]; // probably two unused pools
#ifdef BETTER_REVERB
struct SoundAllocPool gBetterReverbPool;
#endif
struct SoundAllocPool gSeqAndBankPool;
struct SoundAllocPool gPersistentCommonPool;
struct SoundAllocPool gTemporaryCommonPool;

struct SoundMultiPool gSeqLoadedPool;
struct SoundMultiPool gBankLoadedPool;

#ifdef VERSION_SH
struct SoundMultiPool gUnusedLoadedPool;
struct Unk1Pool gUnkPool1;

struct SampleCacheEntry {
    s8 used;
    s8 medium;
    u8 bankId;
    u32 pad;
    u8 *cachedAddr;
    u8 *originalAddr;
    u32 size;
};

struct SampleCache {
    /*0x00*/ struct SoundAllocPool pool;
    /*0x10*/ struct SampleCacheEntry entries[64];
    /*0x510*/ s32 numEntries;
    /*0x514*/ u32 unk514;
};

static struct SampleCache sPersistentSamples;
static struct SampleCache sTemporarySamples;
#endif

struct PoolSplit sSessionPoolSplit;
struct PoolSplit2 sSeqAndBankPoolSplit;
struct PoolSplit sPersistentCommonPoolSplit;
struct PoolSplit sTemporaryCommonPoolSplit;

#ifdef VERSION_SH
u8 gUnkLoadStatus[MAX_NUM_SOUNDBANKS];
#endif
u8 gBankLoadStatus[MAX_NUM_SOUNDBANKS];
u8 gSeqLoadStatus[0x100];

#if defined(VERSION_EU) || defined(VERSION_SH)
volatile u8 gAudioResetStatus;
u8 gAudioResetPresetIdToLoad;
s32 gAudioResetFadeOutFramesLeft;
#endif

extern s32 gMaxAudioCmds;

#ifdef VERSION_SH
static void restore_session_samples(void);
static void unk_pools_init(u32 persistentSize, u32 temporarySize);
#endif

#if defined(VERSION_EU) || ((defined(VERSION_US) || defined(VERSION_JP)) && !AUDIO_LINEAR_ENVELOPES)
/**
 * Assuming 'k' in [9, 24],
 * Computes a newton's method step for f(x) = x^k - d
 */
f64 root_newton_step(f64 x, s32 k, f64 d) {
    f64 deg2 = x * x;
    f64 deg4 = deg2 * deg2;
    f64 deg8 = deg4 * deg4;
    s32 degree = k - 9;
    f64 fx;

    f64 deriv = deg8;
    if (degree & (1 << 0)) {
        deriv *= x;
    }
    if (degree & (1 << 1)) {
        deriv *= deg2;
    }
    if (degree & (1 << 2)) {
        deriv *= deg4;
    }
    if (degree & (1 << 3)) {
        deriv *= deg8;
    }
    fx = deriv * x - d;
    deriv *= k;
    return x - fx / deriv;
}

/**
 * Assuming 'k' in [9, 24],
 * Computes d ^ (1/k)
 *
 * @return the root, or 1.0 if d is 0
 */
f64 kth_root(f64 d, s32 k) {
    f64 root = 1.5;
    f64 next;
    f64 diff;
    s32 i;
    if (d == 0.0) {
        root = 1.0;
    } else {
        for (i = 0; i < 64; i++) {
            next = root_newton_step(root, k, d);
            diff = next - root;

            if (diff < 0) {
                diff = -diff;
            }

            if (diff < 1e-07) {
                root = next;
                break;
            } else {
                root = next;
            }
        }
    }

    return root;
}

#if defined(VERSION_EU)
void build_vol_rampings_table(s32 UNUSED unused, s32 len) {
    s32 i;
    s32 step;
    s32 d;
    s32 k = len / 8;

    for (step = 0, i = 0; i < 0x400; step += 32, i++) {
        d = step;
        if (step == 0) {
            d = 1;
        }

        gLeftVolRampings[0][i] = kth_root(d, k - 1);
        gRightVolRampings[0][i] = kth_root(1.0 / d, k - 1) * 65536.0;
        gLeftVolRampings[1][i] = kth_root(d, k);
        gRightVolRampings[1][i] = kth_root(1.0 / d, k) * 65536.0;
        gLeftVolRampings[2][i] = kth_root(d, k + 1);
        gRightVolRampings[2][i] = kth_root(1.0 / d, k + 1) * 65536.0;
    }
}
#else
static void build_volume_ramp(f32 *lhs, f32 *rhs, s32 samples) {
    for (s32 i = 0; i < (1 << VOL_RAMPING_EXPONENT); i++) {
        f64 root = kth_root(i << (15 - VOL_RAMPING_EXPONENT), samples / 8);
        lhs[i] = 65536.0 * root;
        rhs[i] = 1.0 / root;
    }
}

// Reuse the three production tables across rates. Four updates per retrace
// need only the center length and its two eight-sample neighbors.
static void configure_volume_ramps(s32 target) {
    static s32 previous = 544; // Compiled tables cover 128, 136 and 144 samples.
    if ((previous == 512) != (target == 512)) {
        build_volume_ramp(gVolRampingLhs144, gVolRampingRhs144, target == 512 ? 120 : 144);
    }
    if ((previous == 608) != (target == 608)) {
        build_volume_ramp(gVolRampingLhs128, gVolRampingRhs128, target == 608 ? 152 : 128);
        build_volume_ramp(gVolRampingLhs136, gVolRampingRhs136, target == 608 ? 160 : 136);
    }
    previous = target;
}
#endif
#endif

void reset_bank_and_seq_load_status(void) {
    // Zero represents SOUND_LOAD_STATUS_NOT_LOADED in every table.
    bzero(gBankLoadStatus, sizeof(gBankLoadStatus));
#ifdef VERSION_SH
    bzero(gUnkLoadStatus, sizeof(gUnkLoadStatus));
#endif
    bzero(gSeqLoadStatus, sizeof(gSeqLoadStatus));
}

void discard_bank(s32 bankId) {
    s32 i;

#if defined(VERSION_US) || defined(VERSION_JP)
    // Submitted commands still reference ADPCM books and loop state in this bank.
    audio_wait_for_bank_readers();
#endif

    for (i = 0; i < gMaxSimultaneousNotes; i++) {
        struct Note *note = &gNotes[i];

#if defined(VERSION_EU)
        if (note->noteSubEu.bankId == bankId) {
#else
        if (note->bankId == bankId) {
#endif
            // (These prints are unclear. Arguments are picked semi-randomly.)
            eu_stubbed_printf_1("Warning:Kill Note  %x \n", i);
#ifdef VERSION_SH
            if (note->unkSH34 == NOTE_PRIORITY_DISABLED && note->priority) {
#else
            if (note->priority >= NOTE_PRIORITY_MIN) {
#endif
#if defined(VERSION_EU)
                eu_stubbed_printf_3("Kill Voice %d (ID %d) %d\n", note->waveId, bankId, note->priority);
#endif
                eu_stubbed_printf_0("Warning: Running Sequence's data disappear!\n");
                note->parentLayer->enabled = FALSE; // is 0x48, should be 0x44
                note->parentLayer->finished = TRUE;
            }
            note_disable(note);
            audio_list_remove(&note->listItem);
            audio_list_push_back(&gNoteFreeLists.disabled, &note->listItem);
        }
    }
}

void discard_sequence(s32 seqId) {
    s32 i;

    for (i = 0; i < SEQUENCE_PLAYERS; i++) {
        if (gSequencePlayers[i].enabled && gSequencePlayers[i].seqId == seqId) {
#if defined(VERSION_EU) || defined(VERSION_SH)
            sequence_player_disable(&gSequencePlayers[i]);
#else
            sequence_player_disable(gSequencePlayers + i);
#endif
        }
    }
}

static u8 *reserve_audio_bytes(struct SoundAllocPool *pool, u32 size) {
    u8 *start = pool->cur;
    u32 alignedSize = ALIGN16(size);
    // Test remaining capacity before forming a pointer past the end of the pool.
    if (start == NULL || alignedSize < size || alignedSize > pool->size
        || (u32) (start - pool->start) > pool->size - alignedSize) {
        return NULL;
    }
    pool->cur += alignedSize;
#if defined(VERSION_EU) || defined(VERSION_SH)
    pool->numAllocatedEntries++;
#endif
    return start;
}

void *soundAlloc(struct SoundAllocPool *pool, u32 size) {
    u8 *start = reserve_audio_bytes(pool, size);
    if (start != NULL) {
        bzero(start, ALIGN16(size));
    }
    return start;
}

#ifdef VERSION_SH
void *sound_alloc_uninitialized(struct SoundAllocPool *pool, u32 size) {
    return reserve_audio_bytes(pool, size);
}
#endif

void sound_alloc_pool_init(struct SoundAllocPool *pool, void *memAddr, u32 size) {
    pool->cur = pool->start = (u8 *) ALIGN16((uintptr_t) memAddr);
#ifdef VERSION_SH
    pool->size = size - ((uintptr_t) memAddr & 0xf);
#else
    pool->size = ALIGN16(size);
#endif
    pool->numAllocatedEntries = 0;
}

void persistent_pool_clear(struct PersistentPool *persistent) {
    persistent->pool.numAllocatedEntries = 0;
    persistent->pool.cur = persistent->pool.start;
    persistent->numEntries = 0;
}

void temporary_pool_clear(struct TemporaryPool *temporary) {
    temporary->pool.numAllocatedEntries = 0;
    temporary->pool.cur = temporary->pool.start;
    temporary->nextSide = 0;
    temporary->entries[0].ptr = temporary->pool.start;
    temporary->entries[1].ptr = temporary->pool.start + temporary->pool.size;
    temporary->entries[0].id = -1;
    temporary->entries[1].id = -1;
}

void sound_init_main_pools(s32 sizeForAudioInitPool) {
    sound_alloc_pool_init(&gAudioInitPool, gAudioHeap, sizeForAudioInitPool);
    sound_alloc_pool_init(&gAudioSessionPool, (gAudioHeap + sizeForAudioInitPool),
                          (gAudioHeapSize - sizeForAudioInitPool));
}

#ifdef PUPPYPRINT_DEBUG
void puppyprint_get_allocated_pools(s32 *audioPoolList) {
    u32 i, j;
    const struct SoundAllocPool *pools[NUM_AUDIO_POOLS] = {
        &gAudioInitPool,
        &gNotesAndBuffersPool,
        &gSeqLoadedPool.persistent.pool,
        &gBankLoadedPool.persistent.pool,
        &gSeqLoadedPool.temporary.pool,
        &gBankLoadedPool.temporary.pool,
#ifdef BETTER_REVERB
        &gBetterReverbPool,
#endif
    };

    for (i = 0, j = 0; j < NUM_AUDIO_POOLS; i += 2, j++) {
        audioPoolList[i] = (s32) pools[j]->size;
        audioPoolList[i + 1] = (s32) (pools[j]->cur - pools[j]->start);
    }
}
#endif

#ifdef VERSION_SH
#define SOUND_ALLOC_FUNC sound_alloc_uninitialized
#else
#define SOUND_ALLOC_FUNC soundAlloc
#endif

void session_pools_init(struct PoolSplit *a) {
    gAudioSessionPool.cur = gAudioSessionPool.start;
    sound_alloc_pool_init(&gNotesAndBuffersPool, SOUND_ALLOC_FUNC(&gAudioSessionPool, a->wantSeq),
                          a->wantSeq);
    sound_alloc_pool_init(&gSeqAndBankPool, SOUND_ALLOC_FUNC(&gAudioSessionPool, a->wantCustom),
                          a->wantCustom);
#ifdef BETTER_REVERB
    sound_alloc_pool_init(&gBetterReverbPool, SOUND_ALLOC_FUNC(&gAudioSessionPool, BETTER_REVERB_SIZE),
                          BETTER_REVERB_SIZE);
#endif
}

void seq_and_bank_pool_init(struct PoolSplit2 *a) {
    gSeqAndBankPool.cur = gSeqAndBankPool.start;
    sound_alloc_pool_init(&gPersistentCommonPool, SOUND_ALLOC_FUNC(&gSeqAndBankPool, a->wantPersistent),
                          a->wantPersistent);
    sound_alloc_pool_init(&gTemporaryCommonPool, SOUND_ALLOC_FUNC(&gSeqAndBankPool, a->wantTemporary),
                          a->wantTemporary);
}

void persistent_pools_init(struct PoolSplit *a) {
    gPersistentCommonPool.cur = gPersistentCommonPool.start;
    gPersistentCommonPool.numAllocatedEntries = 0;
#ifdef SHARE_PERSISTENT_AUDIO_POOL
    (void) a;
    // Keep distinct lookup tables. Both range views cover the common pool for pointer checks.
    sound_alloc_pool_init(&gSeqLoadedPool.persistent.pool, gPersistentCommonPool.start,
                          gPersistentCommonPool.size);
    sound_alloc_pool_init(&gBankLoadedPool.persistent.pool, gPersistentCommonPool.start,
                          gPersistentCommonPool.size);
#else
    sound_alloc_pool_init(&gSeqLoadedPool.persistent.pool,
                          SOUND_ALLOC_FUNC(&gPersistentCommonPool, a->wantSeq), a->wantSeq);
    sound_alloc_pool_init(&gBankLoadedPool.persistent.pool,
                          SOUND_ALLOC_FUNC(&gPersistentCommonPool, a->wantBank), a->wantBank);
#endif
#ifdef VERSION_SH
    sound_alloc_pool_init(&gUnusedLoadedPool.persistent.pool,
                          SOUND_ALLOC_FUNC(&gPersistentCommonPool, a->wantUnused), a->wantUnused);
#endif
    persistent_pool_clear(&gSeqLoadedPool.persistent);
    persistent_pool_clear(&gBankLoadedPool.persistent);
#ifdef VERSION_SH
    persistent_pool_clear(&gUnusedLoadedPool.persistent);
#endif
}

void temporary_pools_init(struct PoolSplit *a) {
    gTemporaryCommonPool.cur = gTemporaryCommonPool.start;
    sound_alloc_pool_init(&gSeqLoadedPool.temporary.pool,
                          SOUND_ALLOC_FUNC(&gTemporaryCommonPool, a->wantSeq), a->wantSeq);
    sound_alloc_pool_init(&gBankLoadedPool.temporary.pool,
                          SOUND_ALLOC_FUNC(&gTemporaryCommonPool, a->wantBank), a->wantBank);
#ifdef VERSION_SH
    sound_alloc_pool_init(&gUnusedLoadedPool.temporary.pool,
                          SOUND_ALLOC_FUNC(&gTemporaryCommonPool, a->wantUnused), a->wantUnused);
#endif
    temporary_pool_clear(&gSeqLoadedPool.temporary);
    temporary_pool_clear(&gBankLoadedPool.temporary);
#ifdef VERSION_SH
    temporary_pool_clear(&gUnusedLoadedPool.temporary);
#endif
}
#undef SOUND_ALLOC_FUNC

#ifdef VERSION_SH
static struct SoundMultiPool *sound_pool_by_index(s32 index) {
    switch (index) {
        case 0:
            return &gSeqLoadedPool;
        case 1:
            return &gBankLoadedPool;
        case 2:
            return &gUnusedLoadedPool;
        default:
            return NULL;
    }
}

static s32 sound_asset_in_use(const struct SoundMultiPool *pool, s32 id) {
    if (pool == &gSeqLoadedPool) {
        for (s32 i = 0; i < SEQUENCE_PLAYERS; i++) {
            if (gSequencePlayers[i].enabled && gSequencePlayers[i].seqId == id) {
                return TRUE;
            }
        }
    } else if (pool == &gBankLoadedPool) {
        for (s32 i = 0; i < gMaxSimultaneousNotes; i++) {
            if (gNotes[i].bankId == id && gNotes[i].noteSubEu.enabled) {
                return TRUE;
            }
        }
    }
    return FALSE;
}
#endif

// Prefer empty space, then discardable data. A lookup breaks ties by protecting
// the last side used. A pending transfer always owns its destination.
static s32 temporary_pool_side(struct SoundMultiPool *pool, u8 *status) {
    struct TemporaryPool *temp = &pool->temporary;
    s32 left = temp->entries[0].id;
    s32 right = temp->entries[1].id;
#ifdef VERSION_SH
    if (pool == &gBankLoadedPool) {
        for (s32 side = 0; side < 2; side++) {
            s32 id = temp->entries[side].id;
            if (id != -1 && status[id] == SOUND_LOAD_STATUS_4 && !sound_asset_in_use(pool, id)) {
                status[id] = SOUND_LOAD_STATUS_DISCARDABLE;
            }
        }
    }
#endif
    if (left == -1 || status[left] == SOUND_LOAD_STATUS_NOT_LOADED) {
        return 0;
    }
    if (right == -1 || status[right] == SOUND_LOAD_STATUS_NOT_LOADED) {
        return 1;
    }
    if (status[left] == SOUND_LOAD_STATUS_DISCARDABLE) {
        return status[right] == SOUND_LOAD_STATUS_DISCARDABLE ? (s32) temp->nextSide : 0;
    }
    if (status[right] == SOUND_LOAD_STATUS_DISCARDABLE) {
        return 1;
    }
#ifdef VERSION_SH
    if (pool != &gUnusedLoadedPool) {
        for (s32 side = 0; side < 2; side++) {
            s32 id = temp->entries[side].id;
            if (status[id] == SOUND_LOAD_STATUS_COMPLETE && !sound_asset_in_use(pool, id)) {
                return side;
            }
        }
    }
    if (status[temp->entries[temp->nextSide].id] != SOUND_LOAD_STATUS_IN_PROGRESS) {
        return temp->nextSide;
    }
#endif
    if (status[left] != SOUND_LOAD_STATUS_IN_PROGRESS) {
        return 0;
    }
    return status[right] != SOUND_LOAD_STATUS_IN_PROGRESS ? 1 : -1;
}

static void *allocate_temporary_asset(struct SoundMultiPool *pool, u32 size, s32 id) {
    struct TemporaryPool *temp = &pool->temporary;
    struct SoundAllocPool *space = &temp->pool;
    if (size > space->size) {
        return NULL;
    }
    u8 *status = pool == &gSeqLoadedPool ? gSeqLoadStatus : gBankLoadStatus;
#ifdef VERSION_SH
    if (pool == &gUnusedLoadedPool) {
        status = gUnkLoadStatus;
    }
#endif
    s32 side = temporary_pool_side(pool, status);
    if (side < 0) {
        return NULL;
    }

    // The left asset grows up from start, the right down from the end.
    // Check both destinations before discarding a note or publishing a new ID.
    struct SeqOrBankEntry *entry = &temp->entries[side];
    struct SeqOrBankEntry *other = &temp->entries[side ^ 1];
    u8 *end = space->start + space->size;
    u8 *start = side == 0 ? space->start : end - size;
#ifdef VERSION_SH
    start = (u8 *) ((uintptr_t) start & ~(uintptr_t) 15);
#endif
    s32 overlaps = side == 0 ? start + size > other->ptr : start < space->cur;
    if (overlaps && other->id != -1 && status[other->id] == SOUND_LOAD_STATUS_IN_PROGRESS) {
        return NULL;
    }

    if (entry->id != -1) {
        status[entry->id] = SOUND_LOAD_STATUS_NOT_LOADED;
        if (pool == &gBankLoadedPool) {
            discard_bank(entry->id);
        }
    }
    entry->ptr = start;
    entry->id = id;
    entry->size = size;
    if (side == 0) {
        space->cur = start + size;
    }
    if (overlaps && other->id != -1) {
        status[other->id] = SOUND_LOAD_STATUS_NOT_LOADED;
        if (pool == &gSeqLoadedPool) {
            discard_sequence(other->id);
        } else {
            discard_bank(other->id);
        }
        other->id = -1;
        if (side == 0) {
            other->ptr = end;
        } else {
            space->cur = space->start;
        }
    }
    temp->nextSide = side ^ 1;
    return start;
}

#ifdef VERSION_SH
void *alloc_bank_or_seq(s32 poolIdx, s32 size, s32 policy, s32 id) {
    struct SoundMultiPool *pool = sound_pool_by_index(poolIdx);
    if (pool == NULL) {
        return NULL;
    }
#else
void *alloc_bank_or_seq(struct SoundMultiPool *pool, s32 size, s32 policy, s32 id) {
#endif
    size = ALIGN16((u32) size);
    if (size <= 0) {
        return NULL;
    }
    struct PersistentPool *persistent = &pool->persistent;
    if (policy != SOUND_POOL_TEMPORARY && persistent->numEntries < ARRAY_COUNT(persistent->entries)) {
#ifdef SHARE_PERSISTENT_AUDIO_POOL
        struct SoundAllocPool *space = &gPersistentCommonPool;
#else
        struct SoundAllocPool *space = &persistent->pool;
#endif
#ifdef VERSION_SH
        void *data = sound_alloc_uninitialized(space, size);
#else
        void *data = soundAlloc(space, size);
#endif
        if (data != NULL) {
            struct SeqOrBankEntry *entry = &persistent->entries[persistent->numEntries++];
            entry->ptr = data;
            entry->size = size;
            entry->id = id;
            return data;
        }
    }
    if (policy == SOUND_POOL_TEMPORARY || policy == SOUND_POOL_EITHER) {
        return allocate_temporary_asset(pool, size, id);
    }
    return NULL;
}

#ifdef VERSION_SH
void *get_bank_or_seq(s32 poolIdx, s32 policy, s32 id) {
    void *data = unk_pool1_lookup(poolIdx, id);
    if (data != NULL || policy == SOUND_POOL_PERMANENT) {
        return data;
    }
    struct SoundMultiPool *pool = sound_pool_by_index(poolIdx);
    if (pool == NULL) {
        return NULL;
    }
#else
void *get_bank_or_seq(struct SoundMultiPool *pool, s32 policy, s32 id) {
#endif
    if (policy != SOUND_POOL_TEMPORARY) {
        struct PersistentPool *persistent = &pool->persistent;
        for (u32 i = 0; i < persistent->numEntries; i++) {
            if (persistent->entries[i].id == id) {
                return persistent->entries[i].ptr;
            }
        }
        if (policy != SOUND_POOL_EITHER) {
            return NULL;
        }
    }

    struct TemporaryPool *temp = &pool->temporary;
    if (temp->entries[0].id == id) {
        temp->nextSide = 1;
        return temp->entries[0].ptr;
    }
    if (temp->entries[1].id == id) {
        temp->nextSide = 0;
        return temp->entries[1].ptr;
    }
    return NULL;
}

#if defined(VERSION_EU) || defined(VERSION_SH)
UNUSED void func_eu_802e27e4_unused(f32 arg0, f32 arg1, u16 *arg2) {
    s32 i;
    f32 tmp[16];

    tmp[0] = (f32) (arg1 * 262159.0f);
    tmp[8] = (f32) (arg0 * 262159.0f);
    tmp[1] = (f32) ((arg1 * arg0) * 262159.0f);
    tmp[9] = (f32) (((arg0 * arg0) + arg1) * 262159.0f);

    for (i = 2; i < 8; i++) {
        //! @bug they probably meant to store the value to tmp[i] and tmp[8 + i]
        arg2[i] = arg1 * tmp[i - 2] + arg0 * tmp[i - 1];
        arg2[8 + i] = arg1 * tmp[6 + i] + arg0 * tmp[7 + i];
    }

    for (i = 0; i < 16; i++) {
        arg2[i] = tmp[i];
    }

#ifdef VERSION_EU
    for (i = 0; i < 8; i++) {
        eu_stubbed_printf_1("%d ", arg2[i]);
    }
    eu_stubbed_printf_0("\n");

    for (i = 8; i < 16; i++) {
        eu_stubbed_printf_1("%d ", arg2[i]);
    }
    eu_stubbed_printf_0("\n");
#endif
}
#endif

#ifdef VERSION_SH
void fill_zero_filter(s16 filter[]) {
    s32 i;
    for (i = 0; i < 8; i++) {
        filter[i] = 0;
    }
}

extern s16 unk_sh_data_3[15 * 8];
extern s16 unk_sh_data_4[15 * 8];
void func_sh_802F0DE8(s16 filter[8], s32 arg1) {
    s32 i;
    s16 *ptr = &unk_sh_data_3[8 * (arg1 - 1)];
    for (i = 0; i < 8; i++) {
        filter[i] = ptr[i];
    }
}

void func_sh_802F0E40(s16 filter[8], s32 arg1) { // Unused
    s32 i;
    s16 *ptr = &unk_sh_data_4[8 * (arg1 - 1)];
    for (i = 0; i < 8; i++) {
        filter[i] = ptr[i];
    }
}

void fill_filter(s16 filter[8], s32 arg1, s32 arg2) {
    s32 i;
    s16 *ptr;
    if (arg1 != 0) {
        func_sh_802F0DE8(filter, arg1);
    } else {
        fill_zero_filter(filter);
    }
    if (arg2 != 0) {
        ptr = &unk_sh_data_4[8 * (arg2 - 1)];
        for (i = 0; i < 8; i++) {
            filter[i] += ptr[i];
        }
    }
}
#endif

void decrease_reverb_gain(void) {
#if defined(VERSION_EU)
    s32 i;
    for (i = 0; i < gNumSynthesisReverbs; i++) {
        gSynthesisReverbs[i].reverbGain -= (gSynthesisReverbs[i].reverbGain / 8);
    }
#elif defined(VERSION_JP) || defined(VERSION_US)
    gSynthesisReverb.reverbGain -= (gSynthesisReverb.reverbGain / 4);
#else
    s32 i, j;
    s32 v0 = ((gAudioBufferParameters.presetUnk4 == 2) ? 2 : 1);
    for (i = 0; i < gNumSynthesisReverbs; i++) {
        for (j = 0; j < v0; j++) {
            gSynthesisReverbs[i].reverbGain -= (gSynthesisReverbs[i].reverbGain / 3);
        }
    }
#endif
}

#if defined(VERSION_EU) || defined(VERSION_SH)
s32 audio_shut_down_and_reset_step(void) {
    s32 i;

    switch (gAudioResetStatus) {
        case 5:
            for (i = 0; i < SEQUENCE_PLAYERS; i++) {
                sequence_player_disable(&gSequencePlayers[i]);
            }
            gAudioResetStatus--;
            break;
        case 4:
            for (i = 0; i < gMaxSimultaneousNotes; i++) {
                if (gNotes[i].noteSubEu.enabled && gNotes[i].adsr.state != ADSR_STATE_DISABLED) {
                    gNotes[i].adsr.fadeOutVel = gAudioBufferParameters.updatesPerFrameInv;
                    gNotes[i].adsr.action |= ADSR_ACTION_RELEASE;
                }
            }
            gAudioResetFadeOutFramesLeft = 0;
            gAudioResetStatus--;
            break;
        case 3:
            gAudioResetStatus--;
            break;
        case 2:
            bzero(&gAiBuffers[0][0], (AIBUFFER_LEN * NUMAIBUFFERS));
            gAudioResetStatus--;
#ifdef VERSION_SH
            restore_session_samples();
#endif
            break;
        case 1:
            audio_reset_session();
            bzero(&gAiBuffers[0][0], (AIBUFFER_LEN * NUMAIBUFFERS));
            gAudioResetStatus = 0;
    }
    return (gAudioResetStatus < 3);
}
#endif

u8 sAudioIsInitialized = FALSE;
// Separate the reverb settings into their own func. Bit unstable currently, so still only runs at boot.
#if defined(VERSION_EU) || defined(VERSION_SH)
void init_reverb_eu(void) {
    s16 *mem;
    struct AudioSessionSettingsEU *preset = &gAudioSessionPresets[0];
    struct SynthesisReverb *reverb;
    struct ReverbSettingsEU *reverbSettings;
    s32 i, j;

    // This is called 4 times for numReverbs to work at higher values. This does eat up some memory
    // though.
    for (j = 0; j < 4; j++) {
        gSynthesisReverbs[j].useReverb = FALSE;

        // Both left and right channels are allocated/cleared together, then separated based on the
        // reverb window size
        if (!sAudioIsInitialized) {
            gSynthesisReverbs[j].ringBuffer.left =
                soundAlloc(&gNotesAndBuffersPool, REVERB_WINDOW_SIZE_MAX * 4);
        }
    }
    gNumSynthesisReverbs = preset->numReverbs;
    for (j = 0; j < gNumSynthesisReverbs; j++) {
        reverb = &gSynthesisReverbs[j];
        reverbSettings =
            &sReverbSettings[MIN((u32) (gAudioResetPresetIdToLoad + j),
                                 (sizeof(sReverbSettings) / sizeof(struct ReverbSettingsEU)) - 1)];
        reverb->windowSize = (reverbSettings->windowSize * 0x40);
        reverb->downsampleRate = reverbSettings->downsampleRate;
        reverb->reverbGain = reverbSettings->gain;
        reverb->useReverb = TRUE;
        if (reverb->windowSize > REVERB_WINDOW_SIZE_MAX) {
            reverb->windowSize = REVERB_WINDOW_SIZE_MAX;
        }
        if (sAudioIsInitialized) {
            bzero(reverb->ringBuffer.left, (REVERB_WINDOW_SIZE_MAX * 4));
        } else {
            reverb->resampleRate = (0x8000 / reverb->downsampleRate);
            reverb->resampleStateLeft = soundAlloc(&gNotesAndBuffersPool, (16 * sizeof(s16)));
            reverb->resampleStateRight = soundAlloc(&gNotesAndBuffersPool, (16 * sizeof(s16)));
            reverb->unk24 = soundAlloc(&gNotesAndBuffersPool, (16 * sizeof(s16)));
            reverb->unk28 = soundAlloc(&gNotesAndBuffersPool, (16 * sizeof(s16)));
            for (i = 0; i < gAudioBufferParameters.updatesPerFrame; i++) {
                mem = soundAlloc(&gNotesAndBuffersPool, DEFAULT_LEN_2CH);
                reverb->items[0][i].toBeDownsampledLeft = mem;
                reverb->items[0][i].toBeDownsampledRight = (mem + (DEFAULT_LEN_1CH / sizeof(s16)));
                mem = soundAlloc(&gNotesAndBuffersPool, DEFAULT_LEN_2CH);
                reverb->items[1][i].toBeDownsampledLeft = mem;
                reverb->items[1][i].toBeDownsampledRight = (mem + (DEFAULT_LEN_1CH / sizeof(s16)));
            }
        }

        reverb->ringBuffer.right = &reverb->ringBuffer.left[reverb->windowSize];
        reverb->nextRingBufferPos = 0;
        reverb->unkC = 0;
        reverb->curFrame = 0;
        reverb->bufSizePerChannel = reverb->windowSize;
        reverb->framesLeftToIgnore = 2;
        if (reverb->downsampleRate != 1) {
            reverb->resampleRate = (0x8000 / reverb->downsampleRate);
            if (sAudioIsInitialized) {
                bzero(reverb->resampleStateLeft, (16 * sizeof(s16)));
                bzero(reverb->resampleStateRight, (16 * sizeof(s16)));
                bzero(reverb->unk24, (16 * sizeof(s16)));
                bzero(reverb->unk28, (16 * sizeof(s16)));

                // All reverb downsample buffers are adjacent in memory, so clear them all in a single
                // call
                bzero(reverb->items[0][0].toBeDownsampledLeft,
                      (DEFAULT_LEN_1CH * 4 * gAudioBufferParameters.updatesPerFrame));
            }
        }
    }
}
#else
void init_reverb_us(s32 presetId) {
    s16 *mem;
    s32 i;

    s32 reverbWindowSize = gReverbSettings[presetId].windowSize;
    gReverbDownsampleRate = gReverbSettings[presetId].downsampleRate;
#ifdef BETTER_REVERB
    struct BetterReverbSettings *betterReverbPreset = &gBetterReverbSettings[gBetterReverbPresetValue];

#ifdef PUPPYPRINT_DEBUG
    if ((s8) gBetterReverbPresetValue < 0
        && (s8) gBetterReverbPresetValue >= -ARRAY_COUNT(gDebugBetterReverbSettings)) {
        betterReverbPreset = &gDebugBetterReverbSettings[ARRAY_COUNT(gDebugBetterReverbSettings)
                                                         + (s8) gBetterReverbPresetValue];
    } else if (gBetterReverbPresetValue >= gBetterReverbPresetCount) {
#else
    if (gBetterReverbPresetValue >= gBetterReverbPresetCount) {
#endif
        aggressf(gBetterReverbPresetCount > 0, "No BETTER_REVERB presets exist!");

        assertf(gBetterReverbPresetValue < gBetterReverbPresetCount,
                "BETTER_REVERB preset value exceeds total number of available presets!");
        betterReverbPreset = &gBetterReverbSettings[0];
    }

    activeBetterReverbPreset = gBetterReverbPresetValue;
    betterReverbLightweight = betterReverbPreset->useLightweightSettings;
    betterReverbDownsampleRate = betterReverbPreset->downsampleRate;
    monoReverb = betterReverbPreset->isMono;
    reverbFilterCount = betterReverbPreset->filterCount;
    betterReverbWindowsSize = betterReverbPreset->windowSize;
    betterReverbRevIndex = betterReverbPreset->reverbIndex;
    betterReverbGainIndex = betterReverbPreset->gainIndex;
    gReverbMults[SYNTH_CHANNEL_LEFT] = betterReverbPreset->reverbMultsL;
    gReverbMults[SYNTH_CHANNEL_RIGHT] = betterReverbPreset->reverbMultsR;

    if (betterReverbDownsampleRate <= 0) {
        toggleBetterReverb = FALSE;
        if (betterReverbWindowsSize >= 0) {
            reverbWindowSize = betterReverbWindowsSize;
        }
    } else {
        toggleBetterReverb = TRUE;
        gReverbDownsampleRate = (1 << (betterReverbDownsampleRate - 1));

        if (betterReverbWindowsSize >= 0) {
            reverbWindowSize = betterReverbWindowsSize;
            if (reverbWindowSize < (DEFAULT_LEN_2CH * 2)
                && betterReverbWindowsSize != 0) { // Minimum window size to not overflow
                reverbWindowSize = (DEFAULT_LEN_2CH * 2);
            }
            reverbWindowSize /= gReverbDownsampleRate;
            reverbWindowSize = ALIGN16(reverbWindowSize);
        }
    }

    reverbFilterCount -= reverbFilterCount % 3;

    if (reverbFilterCount > NUM_ALLPASS) {
        reverbFilterCount = NUM_ALLPASS;
    } else if (reverbFilterCount < 3) {
        reverbFilterCount = 3;
    }
#endif
    if (reverbWindowSize > 0) {
        gSynthesisReverb.useReverb = TRUE;
    } else {
        gSynthesisReverb.useReverb = FALSE;
    }

    if (reverbWindowSize > REVERB_WINDOW_SIZE_MAX) {
        reverbWindowSize = REVERB_WINDOW_SIZE_MAX;
    }
    // Both left and right channels are allocated/cleared together, then separated based on the reverb
    // window size
    if (!sAudioIsInitialized) {
        gSynthesisReverb.ringBuffer.left =
            soundAlloc(&gNotesAndBuffersPool, REVERB_WINDOW_SIZE_MAX * 2 * sizeof(s16));

        gSynthesisReverb.resampleStateLeft = soundAlloc(&gNotesAndBuffersPool, (16 * sizeof(s16)));
        gSynthesisReverb.resampleStateRight = soundAlloc(&gNotesAndBuffersPool, (16 * sizeof(s16)));
        gSynthesisReverb.unk24 = soundAlloc(&gNotesAndBuffersPool, (16 * sizeof(s16)));
        gSynthesisReverb.unk28 = soundAlloc(&gNotesAndBuffersPool, (16 * sizeof(s16)));
        for (i = 0; i < gAudioUpdatesPerFrame; i++) {
            mem = soundAlloc(&gNotesAndBuffersPool, DEFAULT_LEN_2CH);
            gSynthesisReverb.items[0][i].toBeDownsampledLeft = mem;
            gSynthesisReverb.items[0][i].toBeDownsampledRight = (mem + (DEFAULT_LEN_1CH / sizeof(s16)));
            mem = soundAlloc(&gNotesAndBuffersPool, DEFAULT_LEN_2CH);
            gSynthesisReverb.items[1][i].toBeDownsampledLeft = mem;
            gSynthesisReverb.items[1][i].toBeDownsampledRight = (mem + (DEFAULT_LEN_1CH / sizeof(s16)));
        }
    } else {
        bzero(gSynthesisReverb.ringBuffer.left, (REVERB_WINDOW_SIZE_MAX * 2 * sizeof(s16)));
    }

    gSynthesisReverb.ringBuffer.right = &gSynthesisReverb.ringBuffer.left[reverbWindowSize];
    gSynthesisReverb.nextRingBufferPos = 0;
    gSynthesisReverb.unkC = 0;
    gSynthesisReverb.curFrame = 0;
    gSynthesisReverb.bufSizePerChannel = reverbWindowSize;
    gSynthesisReverb.reverbGain = gReverbSettings[presetId].gain;
    gSynthesisReverb.framesLeftToIgnore = 2;
    if (gReverbDownsampleRate != 1) {
        gSynthesisReverb.resampleFlags = A_INIT;
        gSynthesisReverb.resampleRate = (0x8000 / gReverbDownsampleRate);
        if (sAudioIsInitialized) {
            bzero(gSynthesisReverb.resampleStateLeft, (16 * sizeof(s16)));
            bzero(gSynthesisReverb.resampleStateRight, (16 * sizeof(s16)));
            bzero(gSynthesisReverb.unk24, (16 * sizeof(s16)));
            bzero(gSynthesisReverb.unk28, (16 * sizeof(s16)));

            // All reverb downsample buffers are adjacent in memory, so clear them all in a single call
            bzero(gSynthesisReverb.items[0][0].toBeDownsampledLeft,
                  (DEFAULT_LEN_1CH * 4 * gAudioUpdatesPerFrame));
        }
    }

#ifdef BETTER_REVERB
    if (!gSynthesisReverb.useReverb) {
        toggleBetterReverb = FALSE;
    }

    if (betterReverbPreset->gain >= 0) {
        gSynthesisReverb.reverbGain = (u16) betterReverbPreset->gain;
    }

    if (!sAudioIsInitialized) {
        initialize_better_reverb_buffers();
    }

    // This does not have to be reset after being initialized for the first time, which would help speed
    // up load times. However, resetting this allows for proper clearing of the reverb buffers, as well
    // as dynamic customization of the delays array.
    set_better_reverb_buffers(betterReverbPreset->delaysL, betterReverbPreset->delaysR);
#endif
}
#endif

static void select_audio_note_limit(void) {
    // Cache-emulating systems such as ares use the console's shared note budget.
    if ((gEmulator & EMU_CONSOLE) || (gSystemCapabilities & SUPPORTS_CACHING)) {
        gMaxSimultaneousNotes = MAX_SIMULTANEOUS_NOTES_CONSOLE;
    } else {
        gMaxSimultaneousNotes = MAX_SIMULTANEOUS_NOTES_EMULATOR;
    }

    if (gMaxSimultaneousNotes > MAX_SIMULTANEOUS_NOTES) {
        gMaxSimultaneousNotes = MAX_SIMULTANEOUS_NOTES;
    } else if (gMaxSimultaneousNotes < 0) {
        gMaxSimultaneousNotes = 0;
    }
}

#if defined(VERSION_JP) || defined(VERSION_US)
void audio_reset_session(s32 reverbPresetId) {
    if (sAudioIsInitialized) {
        if (gAudioLoadLock != AUDIO_LOCK_UNINITIALIZED) {
            s32 loadLock = gAudioLoadLock;
            gAudioLoadLock = AUDIO_LOCK_LOADING;
            // Finish sample DMA and RSP consumers before clearing their note and pool state.
            audio_wait_for_frame_tasks();

            for (s32 i = 0; i < gMaxSimultaneousNotes; i++) {
                gNotes[i].enabled = FALSE;
            }

#ifdef SHARE_PERSISTENT_AUDIO_POOL
            gPersistentCommonPool.cur = gPersistentCommonPool.start;
            gPersistentCommonPool.numAllocatedEntries = 0;
#endif
            persistent_pool_clear(&gSeqLoadedPool.persistent);
            persistent_pool_clear(&gBankLoadedPool.persistent);
            temporary_pool_clear(&gSeqLoadedPool.temporary);
            temporary_pool_clear(&gBankLoadedPool.temporary);
            reset_bank_and_seq_load_status();

            init_reverb_us(reverbPresetId);
            // Queued PCM remains valid until AI consumes it; new tasks overwrite free output.
            gAudioLoadLock = loadLock;
        }
        return;
    }
#else
void audio_reset_session(void) {
    if (sAudioIsInitialized) {
        persistent_pool_clear(&gSeqLoadedPool.persistent);
        persistent_pool_clear(&gBankLoadedPool.persistent);
        temporary_pool_clear(&gSeqLoadedPool.temporary);
        temporary_pool_clear(&gBankLoadedPool.temporary);
#ifdef VERSION_SH
        persistent_pool_clear(&gUnusedLoadedPool.persistent);
        temporary_pool_clear(&gUnusedLoadedPool.temporary);
#endif
        reset_bank_and_seq_load_status();

        init_reverb_eu();
        return;
    }
    struct AudioSessionSettingsEU *preset = &gAudioSessionPresets[0];
#endif
#if defined(VERSION_JP) || defined(VERSION_US)
    s8 updatesPerFrame;
#endif
#ifdef PUPPYPRINT_DEBUG
    OSTime first = osGetTime();
#endif
    s32 j;
    s32 persistentMem;
    s32 temporaryMem;
    s32 totalMem;
    s32 wantMisc;
/*
#if defined(VERSION_JP) || defined(VERSION_US)
    s32 frames;
    s32 remainingDmas;
    s32 i;
#endif
*/
#ifdef VERSION_EU
    eu_stubbed_printf_1("Heap Reconstruct Start %x\n", gAudioResetPresetIdToLoad);
#endif
    /*
    #if defined(VERSION_JP) || defined(VERSION_US)
        if (gAudioLoadLock != AUDIO_LOCK_UNINITIALIZED) {
            decrease_reverb_gain();
            for (i = 0; i < gMaxSimultaneousNotes; i++) {
                if (gNotes[i].enabled && gNotes[i].adsr.state != ADSR_STATE_DISABLED) {
                    gNotes[i].adsr.fadeOutVel = 0x8000 / gAudioUpdatesPerFrame;
                    gNotes[i].adsr.action |= ADSR_ACTION_RELEASE;
                }
            }

            // Wait for all notes to stop playing
            frames = 0;
            for (;;) {
                wait_for_audio_frames(1);
                frames++;
                if (frames > 4 * 60) {
                    // Break after 4 seconds
                    break;
                }

                for (i = 0; i < gMaxSimultaneousNotes; i++) {
                    if (gNotes[i].enabled)
                        break;
                }

                if (i == gMaxSimultaneousNotes) {
                    // All zero, break early
                    break;
                }
            }

            // Wait for the reverb to finish as well
            decrease_reverb_gain();
            wait_for_audio_frames(3);

            // The audio interface is double buffered; thus, we have to take the
            // load lock for 2 frames for the buffers to free up before we can
            // repurpose memory. Make that 3 frames, just in case.
            gAudioLoadLock = AUDIO_LOCK_LOADING;
            wait_for_audio_frames(3);

            remainingDmas = gCurrAudioFrameDmaCount;
            while (remainingDmas > 0) {
                for (i = 0; i < gCurrAudioFrameDmaCount; i++) {
                    if (osRecvMesg(&gCurrAudioFrameDmaQueue, NULL, OS_MESG_NOBLOCK) == 0)
                        remainingDmas--;
                }
            }
            gCurrAudioFrameDmaCount = 0;

            bzero(&gAiBuffers[0][0], (AIBUFFER_LEN * NUMAIBUFFERS));
        }
    #endif
    */
    gSampleDmaNumListItems = 0;
#if defined(VERSION_EU) || defined(VERSION_SH)
    gAudioBufferParameters.frequency = preset->frequency;
    gAudioBufferParameters.aiFrequency = osAiSetFrequency(gAudioBufferParameters.frequency);
    gAudioBufferParameters.samplesPerFrameTarget =
        ALIGN16(gAudioBufferParameters.frequency / gRefreshRate);
    gAudioBufferParameters.minAiBufferLength = gAudioBufferParameters.samplesPerFrameTarget - 0x10;
    gAudioBufferParameters.maxAiBufferLength = gAudioBufferParameters.samplesPerFrameTarget + 0x10;
#ifdef VERSION_SH
    gAudioBufferParameters.updatesPerFrame =
        (gAudioBufferParameters.samplesPerFrameTarget + 0x10) / 192 + 1;
    gAudioBufferParameters.samplesPerUpdate =
        (gAudioBufferParameters.samplesPerFrameTarget / gAudioBufferParameters.updatesPerFrame) & -8;
#else
    gAudioBufferParameters.updatesPerFrame =
        (gAudioBufferParameters.samplesPerFrameTarget + 0x10) / 160 + 1;
    gAudioBufferParameters.samplesPerUpdate =
        (gAudioBufferParameters.samplesPerFrameTarget / gAudioBufferParameters.updatesPerFrame)
        & 0xfff8;
#endif
    gAudioBufferParameters.samplesPerUpdateMax = gAudioBufferParameters.samplesPerUpdate + 8;
    gAudioBufferParameters.samplesPerUpdateMin = gAudioBufferParameters.samplesPerUpdate - 8;
    gAudioBufferParameters.resampleRate = 32000.0f / FLOAT_CAST(gAudioBufferParameters.frequency);
#ifdef VERSION_SH
    gAudioBufferParameters.unkUpdatesPerFrameScaled =
        (1.0f / 256.0f) / gAudioBufferParameters.updatesPerFrame;
#else
    gAudioBufferParameters.unkUpdatesPerFrameScaled =
        (3.0f / 1280.0f) / gAudioBufferParameters.updatesPerFrame;
#endif
    gAudioBufferParameters.updatesPerFrameInv = 1.0f / gAudioBufferParameters.updatesPerFrame;

    gMaxSimultaneousNotes = preset->maxSimultaneousNotes;
    gVolume = preset->volume;
    gTempoInternalToExternal =
        (u32) (gAudioBufferParameters.updatesPerFrame * 2880000.0f / gTatumsPerBeat / D_EU_802298D0);

    gAudioBufferParameters.presetUnk4 = preset->unk1;
    gAudioBufferParameters.samplesPerFrameTarget *= gAudioBufferParameters.presetUnk4;
    gAudioBufferParameters.maxAiBufferLength *= gAudioBufferParameters.presetUnk4;
    gAudioBufferParameters.minAiBufferLength *= gAudioBufferParameters.presetUnk4;
    gAudioBufferParameters.updatesPerFrame *= gAudioBufferParameters.presetUnk4;

    select_audio_note_limit();

#ifdef VERSION_SH
    if (gAudioBufferParameters.presetUnk4 >= 2) {
        gAudioBufferParameters.maxAiBufferLength -= 0x10;
    }
    gMaxAudioCmds = gMaxSimultaneousNotes * 0x14 * gAudioBufferParameters.updatesPerFrame
                    + preset->numReverbs * 0x20 + 0x1E0;
#else
    gMaxAudioCmds = gMaxSimultaneousNotes * 0x10 * gAudioBufferParameters.updatesPerFrame
                    + preset->numReverbs * 0x20 + 0x300;
#endif
#else
    audio_set_video_rate(gPal50);
    updatesPerFrame = gAudioUpdatesPerFrame;
    gMaxSimultaneousNotes = gAudioSessionSettings.maxSimultaneousNotes;
    gVolume = gAudioSessionSettings.volume;
    select_audio_note_limit();
    gMaxAudioCmds = gMaxSimultaneousNotes * 20 * updatesPerFrame + 320;
#endif

#if defined(VERSION_EU) || defined(VERSION_SH)
    struct AudioSessionSettingsEU *sessionSettings = preset;
#else
    struct AudioSessionSettings *sessionSettings = &gAudioSessionSettings;
#endif
#if defined(VERSION_SH)
    persistentMem = DOUBLE_SIZE_ON_64_BIT(preset->persistentSeqMem + preset->persistentBankMem
                                          + preset->unk18 + preset->unkMem28 + 0x10);
    temporaryMem = DOUBLE_SIZE_ON_64_BIT(preset->temporarySeqMem + preset->temporaryBankMem
                                         + preset->unk24 + preset->unkMem2C + 0x10);
#else
    persistentMem =
        DOUBLE_SIZE_ON_64_BIT(sessionSettings->persistentSeqMem + sessionSettings->persistentBankMem);
    temporaryMem =
        DOUBLE_SIZE_ON_64_BIT(sessionSettings->temporarySeqMem + sessionSettings->temporaryBankMem);
#endif
    totalMem = persistentMem + temporaryMem;
    wantMisc = gAudioSessionPool.size - totalMem - BETTER_REVERB_SIZE;
    sSessionPoolSplit.wantSeq = wantMisc;
    sSessionPoolSplit.wantCustom = totalMem;
    session_pools_init(&sSessionPoolSplit);
    sSeqAndBankPoolSplit.wantPersistent = persistentMem;
    sSeqAndBankPoolSplit.wantTemporary = temporaryMem;
    seq_and_bank_pool_init(&sSeqAndBankPoolSplit);
    sPersistentCommonPoolSplit.wantSeq = DOUBLE_SIZE_ON_64_BIT(sessionSettings->persistentSeqMem);
    sPersistentCommonPoolSplit.wantBank = DOUBLE_SIZE_ON_64_BIT(sessionSettings->persistentBankMem);
#ifdef VERSION_SH
    sPersistentCommonPoolSplit.wantUnused = preset->unk18;
#else
    sPersistentCommonPoolSplit.wantUnused = 0;
#endif
    persistent_pools_init(&sPersistentCommonPoolSplit);
    sTemporaryCommonPoolSplit.wantSeq = DOUBLE_SIZE_ON_64_BIT(sessionSettings->temporarySeqMem);
    sTemporaryCommonPoolSplit.wantBank = DOUBLE_SIZE_ON_64_BIT(sessionSettings->temporaryBankMem);
#ifdef VERSION_SH
    sTemporaryCommonPoolSplit.wantUnused = preset->unk24;
#else
    sTemporaryCommonPoolSplit.wantUnused = 0;
#endif
    temporary_pools_init(&sTemporaryCommonPoolSplit);
#ifdef VERSION_SH
    unk_pools_init(preset->unkMem28, preset->unkMem2C);
#endif
    reset_bank_and_seq_load_status();

#if defined(VERSION_JP) || defined(VERSION_US)
    for (j = 0; j < 2; j++) {
        gAudioCmdBuffers[j] = soundAlloc(&gNotesAndBuffersPool, ALIGN16(gMaxAudioCmds * sizeof(u64)));
    }
#endif

    gNotes = soundAlloc(&gNotesAndBuffersPool, ALIGN16(gMaxSimultaneousNotes * sizeof(struct Note)));
    note_init_all();
    init_note_free_list();

#if defined(VERSION_EU) || defined(VERSION_SH)
    // NOTE: Cannot be computed automatically in the audio heap define; approximation to be used instead
    gNoteSubsEu = soundAlloc(&gNotesAndBuffersPool,
                             ALIGN16((gAudioBufferParameters.updatesPerFrame * gMaxSimultaneousNotes)
                                     * sizeof(struct NoteSubEu)));

    for (j = 0; j != 2; j++) {
        gAudioCmdBuffers[j] = soundAlloc(&gNotesAndBuffersPool, ALIGN16(gMaxAudioCmds * sizeof(u64)));
    }

    init_reverb_eu();
#else
    init_reverb_us(reverbPresetId);
#endif

    init_sample_dma_buffers();

#if defined(VERSION_EU)
    build_vol_rampings_table(0, gAudioBufferParameters.samplesPerUpdate);
#endif

#ifdef VERSION_SH
    D_SH_8034F68C = 0;
    D_SH_803479B4 = 4096;
#endif

    osWritebackDCacheAll();

#if defined(VERSION_JP) || defined(VERSION_US)
    if (gAudioLoadLock != AUDIO_LOCK_UNINITIALIZED) {
        gAudioLoadLock = AUDIO_LOCK_NOT_LOADING;
    }
#endif
    append_puppyprint_log("Audio Initialised in %d" PP_CYCLE_STRING ".",
                          (s32) PP_CYCLE_CONV(osGetTime() - first));

    sAudioIsInitialized = TRUE;
}

#ifdef VERSION_SH
void *unk_pool1_lookup(s32 poolIdx, s32 id) {
    for (s32 i = 0; i < gUnkPool1.pool.numAllocatedEntries; i++) {
        const struct SeqOrBankEntry *entry = &gUnkPool1.entries[i];
        if (entry->poolIndex == poolIdx && entry->id == id) {
            return entry->ptr;
        }
    }
    return NULL;
}

void *unk_pool1_alloc(s32 poolIndex, s32 id, u32 size) {
    s32 index = gUnkPool1.pool.numAllocatedEntries;
    if (index >= ARRAY_COUNT(gUnkPool1.entries)) {
        return NULL;
    }
    void *data = sound_alloc_uninitialized(&gUnkPool1.pool, size);
    if (data != NULL) {
        struct SeqOrBankEntry *entry = &gUnkPool1.entries[index];
        entry->ptr = data;
        entry->poolIndex = poolIndex;
        entry->id = id;
        entry->size = size;
    }
    return data;
}

static void unk_pools_init(u32 persistentSize, u32 temporarySize) {
    void *persistent = sound_alloc_uninitialized(&gPersistentCommonPool, persistentSize);
    void *temporary = sound_alloc_uninitialized(&gTemporaryCommonPool, temporarySize);
    sound_alloc_pool_init(&sPersistentSamples.pool, persistent, persistent ? persistentSize : 0);
    sound_alloc_pool_init(&sTemporarySamples.pool, temporary, temporary ? temporarySize : 0);
    sPersistentSamples.numEntries = 0;
    sTemporarySamples.numEntries = 0;
}

// Cached samples point into RAM. Restore their original medium and address
// only if the bank still refers to the allocation being retired.
static void restore_sample_address(const struct SampleCacheEntry *entry,
                                   struct AudioBankSample *sample) {
    if (sample != NULL && sample->sampleAddr == entry->cachedAddr) {
        sample->sampleAddr = entry->originalAddr;
        sample->medium = entry->medium;
    }
}

static void restore_sample_references(const struct SampleCacheEntry *entry, s32 policy) {
    // Sample bank zero is shared. A missing bank ID is encoded as 0xff.
    if (entry->bankId == 0xff) {
        return;
    }
    for (s32 id = 0; id < gAlCtlHeader->seqCount; id++) {
        const struct CtlEntry *bank = &gCtlEntries[id];
        if (entry->bankId != 0 && bank->bankId1 != entry->bankId && bank->bankId2 != entry->bankId) {
            continue;
        }
        if (get_bank_or_seq(1, policy, id) == NULL || !IS_BANK_LOAD_COMPLETE(id)) {
            continue;
        }

        for (s32 i = 0; i < bank->numInstruments; i++) {
            struct Instrument *instrument = get_instrument_inner(id, i);
            if (instrument == NULL) {
                continue;
            }
            if (instrument->normalRangeLo != 0) {
                restore_sample_address(entry, instrument->lowNotesSound.sample);
            }
            if (instrument->normalRangeHi != 127) {
                restore_sample_address(entry, instrument->highNotesSound.sample);
            }
            restore_sample_address(entry, instrument->normalNotesSound.sample);
        }
        for (s32 i = 0; i < bank->numDrums; i++) {
            struct Drum *drum = get_drum(id, i);
            if (drum != NULL) {
                restore_sample_address(entry, drum->sound.sample);
            }
        }
    }
}

static void restore_session_samples(void) {
    // Only banks in the permanent pool survive the session reset.
    for (s32 i = 0; i < sPersistentSamples.numEntries; i++) {
        restore_sample_references(&sPersistentSamples.entries[i], SOUND_POOL_PERMANENT);
    }
}

static s32 sample_overlaps(const u8 *start, const u8 *end, const u8 *sample, u32 size) {
    // Transfers may belong to separate pools. Compare half-open address ranges.
    return (uintptr_t) sample < (uintptr_t) end && (uintptr_t) sample + size > (uintptr_t) start;
}

static u8 *cache_sample(struct SampleCacheEntry *entry, u8 *data, u32 size, s32 bank, u8 *source,
                        s8 medium) {
    entry->used = TRUE;
    entry->cachedAddr = data;
    entry->size = size;
    entry->bankId = bank;
    entry->originalAddr = source;
    entry->medium = medium;
    return data;
}

u8 *func_sh_802f1d40(u32 size, s32 bank, u8 *source, s8 medium) {
    // The temporary cache wraps. Reserve on a copy until both the bytes and
    // a directory entry are available, so a failed request leaves the cursor intact.
    struct SampleCache *pool = &sTemporarySamples;
    struct SoundAllocPool space = pool->pool;
    u8 *data = sound_alloc_uninitialized(&space, size);
    if (data == NULL) {
        space.cur = space.start;
        data = sound_alloc_uninitialized(&space, size);
        if (data == NULL) {
            return NULL;
        }
    }

    struct SampleCacheEntry *slot = NULL;
    for (s32 i = 0; i < pool->numEntries; i++) {
        struct SampleCacheEntry *entry = &pool->entries[i];
        if (entry->used) {
            if (!sample_overlaps(data, space.cur, entry->cachedAddr, entry->size)) {
                continue;
            }
            restore_sample_references(entry, SOUND_POOL_EITHER);
            entry->used = FALSE;
        }
        if (slot == NULL) {
            slot = entry;
        }
    }
    if (slot == NULL) {
        if (pool->numEntries >= ARRAY_COUNT(pool->entries)) {
            return NULL;
        }
        slot = &pool->entries[pool->numEntries++];
    }

    // A completion for an overwritten reservation must not republish its old address.
    for (s32 i = 0; i < D_SH_8034F68C; i++) {
        struct UnkStructSH8034EC88 *request = &D_SH_8034EC88[i];
        if (!request->isFree
            && sample_overlaps(data, space.cur, request->ramAddr, request->sample->size)) {
            request->isFree = TRUE;
        }
    }
    pool->pool = space;
    return cache_sample(slot, data, size, bank, source, medium);
}

u8 *func_sh_802f1d90(u32 size, s32 bank, u8 *source, s8 medium) {
    struct SampleCache *pool = &sPersistentSamples;
    if (pool->numEntries >= ARRAY_COUNT(pool->entries)) {
        return NULL;
    }
    u8 *data = sound_alloc_uninitialized(&pool->pool, size);
    if (data == NULL) {
        return NULL;
    }
    return cache_sample(&pool->entries[pool->numEntries++], data, size, bank, source, medium);
}
#endif
