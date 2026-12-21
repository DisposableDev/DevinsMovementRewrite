#include <PR/ultratypes.h>

#include "sm64.h"
#include "small_data.h"

#include "buffers/buffers.h"
#include "debugger/assert.h"
#include "dma_async.h"
#include "game/debug.h"
#include "game/game_init.h"
#include "game/main.h"
#include "game/memory.h"
#include "segment_symbols.h"
#include "segments.h"
#include "lz4t.h"
#ifdef UNF
#include "usb/usb.h"
#include "usb/debug.h"
#endif
#include "game/puppyprint.h"

struct MainPoolState {
    s32 tlbEntries;
    struct MainPoolBlock *listHeadL;
    struct MainPoolBlock *listHeadR;
    struct MainPoolState *prev;
};

struct MainPoolBlock {
    struct MainPoolBlock *prev;
    struct MainPoolBlock *next;
};

struct MemoryBlock {
    struct MemoryBlock *next;
    u32 size;
};

struct MemoryPool {
    u32 totalSpace;
    struct MemoryBlock *firstBlock;
    struct MemoryBlock freeList;
};

/**
 * Memory pool for small graphical effects that aren't connected to Objects.
 * Used for colored text, paintings, and environmental snow and bubbles.
 */
struct MemoryPool *gEffectsMemoryPool GP_BSS(gEffectsMemoryPool);

uintptr_t sSegmentTable[32];
u32 sPoolFreeSpace;
u8 *sPoolStart;
u8 *sPoolEnd;
struct MainPoolBlock *sPoolListHeadL;
struct MainPoolBlock *sPoolListHeadR;

static struct MainPoolState *gMainPoolState = NULL;
static s32 sTlbEntries;
static u32 sResidentRightSize;
static u32 sPauseImageRightSize;

uintptr_t set_segment_base_addr(s32 segment, void *addr) {
    sSegmentTable[segment] = ((uintptr_t) addr & 0x1FFFFFFF);
    return sSegmentTable[segment];
}

UNUSED void *get_segment_base_addr(s32 segment) {
    return (void *) (sSegmentTable[segment] | 0x80000000);
}

#ifndef NO_SEGMENTED_MEMORY
void *segmented_to_virtual(const void *addr) {
    size_t segment = ((uintptr_t) addr >> 24);
    size_t offset = ((uintptr_t) addr & 0x00FFFFFF);

    return (void *) ((sSegmentTable[segment] + offset) | 0x80000000);
}

void *virtual_to_segmented(u32 segment, const void *addr) {
    size_t offset = ((uintptr_t) addr & 0x1FFFFFFF) - sSegmentTable[segment];

    return (void *) ((segment << 24) + offset);
}

void move_segment_table_to_dmem(void) {
    Gfx *tempGfxHead = gDisplayListHead;

    for (s32 i = 0; i < 16; i++) {
        gSPSegment(tempGfxHead++, i, sSegmentTable[i]);
    }

    gDisplayListHead = tempGfxHead;
}
#else
void *segmented_to_virtual(const void *addr) {
    return (void *) addr;
}

void *virtual_to_segmented(u32 segment, const void *addr) {
    return (void *) addr;
}

void move_segment_table_to_dmem(void) {
}
#endif

/**
 * Initialize the main memory pool. This pool is conceptually a pair of stacks
 * that grow inward from the left and right. Freeing a block also frees any
 * newer blocks allocated on its side.
 */
void main_pool_init(void *start, void *end) {
    sPoolStart = (u8 *) ALIGN16((uintptr_t) start) + 16;
    sPoolEnd = (u8 *) ALIGN16((uintptr_t) end - 15) - 16;
    sPoolFreeSpace = sPoolEnd - sPoolStart;
    gMainPoolState = NULL;
    sTlbEntries = 0;
    sResidentRightSize = 0;
    sPauseImageRightSize = 0;

    sPoolListHeadL = (struct MainPoolBlock *) (sPoolStart - 16);
    sPoolListHeadR = (struct MainPoolBlock *) sPoolEnd;
    sPoolListHeadL->prev = NULL;
    sPoolListHeadL->next = NULL;
    sPoolListHeadR->prev = NULL;
    sPoolListHeadR->next = NULL;
#ifdef PUPPYPRINT_DEBUG
    mempool = sPoolFreeSpace;
#endif
}

/**
 * Allocate a block of memory from the pool of given size, and from the
 * specified side of the pool (MEMORY_POOL_LEFT or MEMORY_POOL_RIGHT).
 * If there is not enough space, return NULL.
 */
void *main_pool_alloc(u32 size, u32 side) {
    struct MainPoolBlock *newListHead;
    void *addr = NULL;

    // Check before rounding so a large request cannot wrap past the RAM limit.
    if (size > sPoolFreeSpace) {
        return NULL;
    }
    size = ALIGN16(size) + 16;
    if (sPoolFreeSpace >= size) {
        sPoolFreeSpace -= size;
        if (side == MEMORY_POOL_LEFT) {
            newListHead = (struct MainPoolBlock *) ((u8 *) sPoolListHeadL + size);
            sPoolListHeadL->next = newListHead;
            newListHead->prev = sPoolListHeadL;
            newListHead->next = NULL;
            addr = (u8 *) sPoolListHeadL + 16;
            sPoolListHeadL = newListHead;
        } else {
            newListHead = (struct MainPoolBlock *) ((u8 *) sPoolListHeadR - size);
            sPoolListHeadR->prev = newListHead;
            newListHead->next = sPoolListHeadR;
            newListHead->prev = NULL;
            sPoolListHeadR = newListHead;
            addr = (u8 *) sPoolListHeadR + 16;
        }
    }
    return addr;
}

void main_pool_report_exhaustion(const char *operation, u32 size) {
    if (osMemSize <= BASE_RDRAM_SIZE) {
        errorf("Out of RAM on a 4 MiB console\n%s\nRequested %u bytes, %u bytes available", operation,
               size, main_pool_available());
    }
}

/**
 * Free a block of memory that was allocated from the pool. The block must be
 * the most recently allocated block from its end of the pool, otherwise all
 * newer blocks are freed as well.
 * Return the amount of free space left in the pool.
 */
u32 main_pool_free(void *addr) {
    struct MainPoolBlock *block = (struct MainPoolBlock *) ((u8 *) addr - 16);
    struct MainPoolBlock *oldListHead = (struct MainPoolBlock *) ((u8 *) addr - 16);

    if (oldListHead < sPoolListHeadL) {
        while (oldListHead->next != NULL) {
            oldListHead = oldListHead->next;
        }
        sPoolListHeadL = block;
        sPoolListHeadL->next = NULL;
        sPoolFreeSpace += (uintptr_t) oldListHead - (uintptr_t) sPoolListHeadL;
    } else {
        while (oldListHead->prev != NULL) {
            oldListHead = oldListHead->prev;
        }
        sPoolListHeadR = block->next;
        sPoolListHeadR->prev = NULL;
        sPoolFreeSpace += (uintptr_t) sPoolListHeadR - (uintptr_t) oldListHead;
    }
    return sPoolFreeSpace;
}

/**
 * Resize the last block allocated from the left side in place.
 * On failure, the original allocation remains live.
 */
void *main_pool_realloc(void *addr, u32 size) {
    struct MainPoolBlock *block = (struct MainPoolBlock *) ((u8 *) addr - 16);
    if (block->next != sPoolListHeadL) {
        return NULL;
    }
    u32 currentSize = (u8 *) sPoolListHeadL - (u8 *) addr;
    if (size > sPoolFreeSpace + currentSize) {
        return NULL;
    }
    main_pool_free(addr);
    return main_pool_alloc(size, MEMORY_POOL_LEFT);
}

/**
 * Return the size of the largest block that can currently be allocated from the
 * pool.
 */
u32 main_pool_available(void) {
    return sPoolFreeSpace >= 16 ? sPoolFreeSpace - 16 : 0;
}

/**
 * Push pool state, to be restored later. Return the amount of free space left
 * in the pool.
 */
u32 main_pool_push_state(void) {
    struct MainPoolState *prevState = gMainPoolState;
    struct MainPoolBlock *lhead = sPoolListHeadL;
    struct MainPoolBlock *rhead = sPoolListHeadR;

    struct MainPoolState *state = main_pool_alloc(sizeof(*state), MEMORY_POOL_LEFT);
    if (state == NULL) {
        main_pool_report_exhaustion("Save level memory state", sizeof(*gMainPoolState));
        errorf("Unable to save level memory state");
    }
    state->tlbEntries = sTlbEntries;
    state->listHeadL = lhead;
    state->listHeadR = rhead;
    state->prev = prevState;
    gMainPoolState = state;
    return sPoolFreeSpace;
}

/**
 * Restore pool state from a previous call to main_pool_push_state. Return the
 * amount of free space left in the pool.
 */
u32 main_pool_pop_state(void) {
    // Only mappings backed by allocations in this checkpoint are retired.
    while (sTlbEntries > gMainPoolState->tlbEntries) {
        osUnmapTLB(--sTlbEntries);
    }
    sPoolListHeadL = gMainPoolState->listHeadL;
    sPoolListHeadR = gMainPoolState->listHeadR;
    sPoolFreeSpace = (u8 *) sPoolListHeadR - (u8 *) sPoolListHeadL - 16;
    sPoolListHeadL->next = NULL;
    sPoolListHeadR->prev = NULL;
    gMainPoolState = gMainPoolState->prev;
    return sPoolFreeSpace;
}

s32 main_pool_tlb_entries(void) {
    return sTlbEntries;
}

static s32 main_pool_can_move_right_edge(u32 size) {
    struct MainPoolBlock *rightEdge =
        (struct MainPoolBlock *) (sPoolEnd - sResidentRightSize - sPauseImageRightSize);
    if (sPoolListHeadR != rightEdge || (size != 0 && sPoolFreeSpace < size + 16)) {
        return FALSE;
    }
    for (struct MainPoolState *state = gMainPoolState; state != NULL; state = state->prev) {
        u32 freeSpace = (u8 *) state->listHeadR - (u8 *) state->listHeadL - 16;
        if (state->listHeadR != rightEdge || (size != 0 && freeSpace < size + 16)) {
            return FALSE;
        }
    }
    return TRUE;
}

static void main_pool_move_right_edge(struct MainPoolBlock *rightEdge, s32 delta) {
    rightEdge->prev = NULL;
    rightEdge->next = NULL;
    sPoolListHeadR = rightEdge;
    sPoolFreeSpace += delta;
    for (struct MainPoolState *state = gMainPoolState; state != NULL; state = state->prev) {
        state->listHeadR = rightEdge;
    }
}

// Reserve one block across level/area pool restores when the right stack is empty.
void *main_pool_alloc_resident(u32 size) {
    if (size > sPoolFreeSpace) {
        return NULL;
    }
    size = ALIGN16(size);
    if (size == 0 || sResidentRightSize != 0 || sPauseImageRightSize != 0
        || !main_pool_can_move_right_edge(size)) {
        return NULL;
    }
    sResidentRightSize = size;
    main_pool_move_right_edge((struct MainPoolBlock *) (sPoolEnd - size), -(s32) size);
    return (u8 *) sPoolListHeadR + 16;
}

s32 main_pool_free_resident(void *addr) {
    if (sPauseImageRightSize != 0 || sResidentRightSize == 0
        || addr != sPoolEnd - sResidentRightSize + 16 || !main_pool_can_move_right_edge(0)) {
        return FALSE;
    }
    main_pool_move_right_edge((struct MainPoolBlock *) sPoolEnd, sResidentRightSize);
    sResidentRightSize = 0;
    return TRUE;
}

// The shorter-lived pause image sits below the overlay so either scene bank can be restored.
void *main_pool_alloc_pause_image(u32 size) {
    if (size > sPoolFreeSpace || sPauseImageRightSize != 0) {
        return NULL;
    }
    size = ALIGN16(size);
    if (size == 0 || !main_pool_can_move_right_edge(size)) {
        return NULL;
    }
    sPauseImageRightSize = size;
    main_pool_move_right_edge((struct MainPoolBlock *) (sPoolEnd - sResidentRightSize - size),
                              -(s32) size);
    return (u8 *) sPoolListHeadR + 16;
}

s32 main_pool_free_pause_image(void *addr) {
    if (sPauseImageRightSize == 0 || addr != (u8 *) sPoolListHeadR + 16
        || !main_pool_can_move_right_edge(0)) {
        return FALSE;
    }
    main_pool_move_right_edge((struct MainPoolBlock *) (sPoolEnd - sResidentRightSize),
                              sPauseImageRightSize);
    sPauseImageRightSize = 0;
    return TRUE;
}

/**
 * Perform a DMA read from ROM. The transfer is split into 4KB blocks, and this
 * function blocks until completion.
 */
void dma_read(u8 *dest, u8 *srcStart, u8 *srcEnd) {
    u32 size = ALIGN16(srcEnd - srcStart);

    osInvalDCache(dest, size);
    while (size != 0) {
        u32 copySize = (size >= 0x1000) ? 0x1000 : size;

        dma_submit(&gDmaIoMesg, OS_MESG_PRI_NORMAL, OS_READ, (uintptr_t) srcStart, dest, copySize,
                   &gDmaMesgQueue);
        osRecvMesg(&gDmaMesgQueue, &gMainReceivedMesg, OS_MESG_BLOCK);

        dest += copySize;
        srcStart += copySize;
        size -= copySize;
    }
}

/**
 * Perform a DMA read from ROM, allocating space in the memory pool to write to.
 * Return the destination address.
 */
static void *dynamic_dma_read(u8 *srcStart, u8 *srcEnd, u32 side, u32 alignment, u32 bssLength) {
    u32 size = ALIGN16(srcEnd - srcStart);
    u32 offset = 0;

    if (alignment && side == MEMORY_POOL_LEFT) {
        offset =
            ALIGN(((uintptr_t) sPoolListHeadL + 16), alignment) - ((uintptr_t) sPoolListHeadL + 16);
    }

    void *dest = main_pool_alloc((offset + size + bssLength), side);
    if (dest != NULL) {
        dma_read(((u8 *) dest + offset), srcStart, srcEnd);
        if (bssLength) {
            bzero(((u8 *) dest + offset + size), bssLength);
        }
    }
    return dest;
}

#ifndef NO_SEGMENTED_MEMORY
#define TLB_PAGE_SIZE 4096

static void map_segment_tlb(uintptr_t virtualAddress, uintptr_t physicalAddress, u32 size) {
    for (u32 offset = 0; offset < size; offset += 2 * TLB_PAGE_SIZE) {
        u32 evenPage = physicalAddress + offset;
        u32 oddPage = (size - offset > TLB_PAGE_SIZE) ? evenPage + TLB_PAGE_SIZE : (u32) -1;
        osMapTLB(sTlbEntries++, OS_PM_4K, (void *) (virtualAddress + offset), evenPage, oddPage, -1);
    }
}

/**
 * Load data from ROM into a newly allocated block, and set the segment base
 * address to this block.
 */
void *load_segment(s32 segment, u8 *srcStart, u8 *srcEnd, u32 side, u8 *bssStart, u8 *bssEnd) {
    void *addr;

    if ((bssStart != NULL) && (side == MEMORY_POOL_LEFT)) {
        u32 romSize = srcEnd - srcStart;
        u32 bssSize = bssEnd - bssStart;
        u32 mappedSize = ALIGN16(romSize) + bssSize;
        s32 pages = ALIGN(mappedSize, 2 * TLB_PAGE_SIZE) / (2 * TLB_PAGE_SIZE);
        if (pages > GAME_TLB_ENTRIES - sTlbEntries) {
            return NULL;
        }
        addr = dynamic_dma_read(srcStart, srcEnd, side, TLB_PAGE_SIZE, bssSize);
        if (addr != NULL) {
            u8 *realAddr = (u8 *) ALIGN((uintptr_t) addr, TLB_PAGE_SIZE);
            uintptr_t virtualAddr = (uintptr_t) segment << 24;
            map_segment_tlb(virtualAddr, VIRTUAL_TO_PHYSICAL(realAddr), mappedSize);
            // Use the mapped alias from which the CPU will fetch overlay instructions.
            osInvalICache((void *) virtualAddr, romSize);
            set_segment_base_addr(segment, realAddr);
        }
    } else {
        addr = dynamic_dma_read(srcStart, srcEnd, side, 0, 0);
        if (addr != NULL) {
            set_segment_base_addr(segment, addr);
        }
    }
    if (addr == NULL) {
        main_pool_report_exhaustion("Load raw segment", srcEnd - srcStart);
    }
#ifdef PUPPYPRINT_DEBUG
    u32 ppSize = ALIGN16(srcEnd - srcStart) + 16;
    set_segment_memory_printout(segment, ppSize);
#endif
    return addr;
}

/*
 * Reserve the pool tail from the fixed address, then initialize just the
 * overlay's data and BSS. The tail may extend into Expansion Pak memory.
 */
void *load_to_fixed_pool_addr(u8 *destAddr, u8 *srcStart, u8 *srcEnd, u8 *bssEnd) {
    u8 *right = (u8 *) sPoolListHeadR;
    if (destAddr >= bssEnd || srcEnd <= srcStart) {
        return NULL;
    }
    u32 overlaySize = bssEnd - destAddr;
    if (bssEnd > right) {
        main_pool_report_exhaustion("Load fixed-address overlay", overlaySize);
        return NULL;
    }
    if (ALIGN16(srcEnd - srcStart) > overlaySize) {
        return NULL;
    }
    void *dest = main_pool_alloc(right - destAddr, MEMORY_POOL_RIGHT);
    if (dest != NULL) {
        bzero(dest, overlaySize);
        osWritebackDCacheAll();
        dma_read(dest, srcStart, srcEnd);
        osInvalICache(dest, overlaySize);
        osInvalDCache(dest, overlaySize);
    } else {
        main_pool_report_exhaustion("Reserve fixed-address overlay", right - destAddr);
    }
    return dest;
}

#define DMA_ASYNC_HEADER_SIZE 16

/**
 * Decompress the block of ROM data from srcStart to srcEnd and return a
 * pointer to an allocated buffer holding the decompressed data. Set the
 * base address of segment to this address.
 * Allocation failure returns NULL without starting payload DMA or publishing a segment.
 */
void *load_segment_decompress(s32 segment, u8 *srcStart, u8 *srcEnd) {
    if (srcEnd - srcStart <= DMA_ASYNC_HEADER_SIZE) {
        return NULL;
    }

    u32 fullScratchSize = srcEnd - srcStart + LZ4T_WILD_COPY_PADDING;
    u32 scratchSize = fullScratchSize;
    u32 decompressedSize;
    u32 outputSize;
    u8 *scratch;
    void *dest = NULL;
    s32 fullBuffer = TRUE;
    for (;;) {
        u32 needed = scratchSize;
        scratch = main_pool_alloc(scratchSize, MEMORY_POOL_RIGHT);
        if (scratch != NULL) {
            dma_read(scratch, srcStart, srcStart + DMA_ASYNC_HEADER_SIZE);
            // The LZ4T header stores the decompressed size at byte offset 4.
            decompressedSize = *(u32 *) (scratch + 4);
            if (decompressedSize > (u32) -1 - LZ4T_WILD_COPY_PADDING) {
                main_pool_free(scratch);
                return NULL;
            }
            outputSize = decompressedSize + (fullBuffer ? LZ4T_WILD_COPY_PADDING : 0);
            dest = main_pool_alloc(outputSize, MEMORY_POOL_LEFT);
            if (dest != NULL) {
                break;
            }
            main_pool_free(scratch);
            needed += outputSize + 16;
        }
        if (!fullBuffer || ALIGN16(fullScratchSize) < LZ4T_WINDOW_SCRATCH) {
            main_pool_report_exhaustion("Load compressed segment", needed);
            return NULL;
        }
        // The fast decoder stays in use whenever its full input and output fit.
        fullBuffer = FALSE;
        scratchSize = LZ4T_WINDOW_SCRATCH;
    }

    u8 *payload = srcStart + DMA_ASYNC_HEADER_SIZE;
    if (fullBuffer) {
        struct DMAAsyncCtx asyncCtx;
        dma_async_ctx_init(&asyncCtx, scratch + DMA_ASYNC_HEADER_SIZE, payload, srcEnd);
        lz4t_unpack(scratch, dest, &asyncCtx);
        // Release the temporary output padding before the next segment allocation.
        if (ALIGN16(outputSize) != ALIGN16(decompressedSize)) {
            main_pool_realloc(dest, decompressedSize);
        }
    } else if (!lz4t_unpack_windowed(scratch, payload, srcEnd, dest, decompressedSize)) {
        main_pool_free(dest);
        main_pool_free(scratch);
        return NULL;
    }
    set_segment_base_addr(segment, dest);
    main_pool_free(scratch);

#ifdef PUPPYPRINT_DEBUG
    u32 ppSize = ALIGN16(decompressedSize) + 16;
    set_segment_memory_printout(segment, ppSize);
#endif
    return dest;
}

void load_engine_code_segment(void) {
    void *startAddr = (void *) _engineSegmentStart;
    u32 totalSize = _engineSegmentEnd - _engineSegmentStart;
    // UNUSED u32 alignedSize = ALIGN16(_engineSegmentRomEnd - _engineSegmentRomStart);

    bzero(startAddr, totalSize);
    osWritebackDCacheAll();
    dma_read(startAddr, _engineSegmentRomStart, _engineSegmentRomEnd);
    osInvalICache(startAddr, totalSize);
    osInvalDCache(startAddr, totalSize);

    // DMA rounds up to 16 bytes; restore the BSS zeros overwritten by its tail.
    u32 paddingSize = ALIGN16(totalSize) - totalSize;
    if (paddingSize != 0) {
        u8 *padding = (u8 *) startAddr + totalSize;
        bzero(padding, paddingSize);
        osWritebackDCache(padding, paddingSize);
    }
}
#endif

/**
 * Allocate an allocation-only pool from the main pool. This pool doesn't
 * support freeing allocated memory.
 * Return NULL if there is not enough space in the main pool.
 */
struct AllocOnlyPool *alloc_only_pool_init(u32 size, u32 side) {
    void *addr;
    struct AllocOnlyPool *subPool = NULL;

    size = ALIGN4(size);
    addr = main_pool_alloc(size + sizeof(struct AllocOnlyPool), side);
    if (addr != NULL) {
        subPool = (struct AllocOnlyPool *) addr;
        subPool->totalSpace = size;
        subPool->usedSpace = 0;
        subPool->startPtr = (u8 *) addr + sizeof(struct AllocOnlyPool);
        subPool->freePtr = (u8 *) addr + sizeof(struct AllocOnlyPool);
    } else {
        main_pool_report_exhaustion("Create level or graphics pool",
                                    size + sizeof(struct AllocOnlyPool));
    }
    return subPool;
}

/**
 * Allocate from an allocation-only pool.
 * Return NULL if there is not enough space.
 */
void *alloc_only_pool_alloc(struct AllocOnlyPool *pool, s32 size) {
    void *addr = NULL;

    size = ALIGN4(size);
    if (size > 0 && pool->usedSpace + size <= pool->totalSpace) {
        addr = pool->freePtr;
        pool->freePtr += size;
        pool->usedSpace += size;
    }
    return addr;
}

/**
 * Resize an allocation-only pool.
 * If the pool is increasing in size, the pool must be the last thing allocated
 * from the left end of the main pool.
 * The pool does not move.
 */
struct AllocOnlyPool *alloc_only_pool_resize(struct AllocOnlyPool *pool, u32 size) {
    struct AllocOnlyPool *newPool;

    size = ALIGN4(size);
    newPool = main_pool_realloc(pool, size + sizeof(struct AllocOnlyPool));
    if (newPool != NULL) {
        pool->totalSpace = size;
    }
    return newPool;
}

/**
 * Allocate a memory pool from the main pool. This pool supports arbitrary
 * order for allocation/freeing.
 * Return NULL if there is not enough space in the main pool.
 */
struct MemoryPool *mem_pool_init(u32 size, u32 side) {
    void *addr;
    struct MemoryBlock *block;
    struct MemoryPool *pool = NULL;

    size = ALIGN4(size);
    addr = main_pool_alloc(size + sizeof(struct MemoryPool), side);
    if (addr != NULL) {
        pool = (struct MemoryPool *) addr;

        pool->totalSpace = size;
        pool->firstBlock = (struct MemoryBlock *) ((u8 *) addr + sizeof(struct MemoryPool));
        pool->freeList.next = (struct MemoryBlock *) ((u8 *) addr + sizeof(struct MemoryPool));

        block = pool->firstBlock;
        block->next = NULL;
        block->size = pool->totalSpace;
    }
    return pool;
}

/**
 * Allocate from a memory pool. Return NULL if there is not enough space.
 */
void *mem_pool_alloc(struct MemoryPool *pool, u32 size) {
    struct MemoryBlock *freeBlock = &pool->freeList;
    void *addr = NULL;

    size = ALIGN4(size) + sizeof(struct MemoryBlock);
    while (freeBlock->next != NULL) {
        if (freeBlock->next->size >= size) {
            addr = (u8 *) freeBlock->next + sizeof(struct MemoryBlock);
            if (freeBlock->next->size - size <= sizeof(struct MemoryBlock)) {
                freeBlock->next = freeBlock->next->next;
            } else {
                struct MemoryBlock *newBlock = (struct MemoryBlock *) ((u8 *) freeBlock->next + size);
                newBlock->size = freeBlock->next->size - size;
                newBlock->next = freeBlock->next->next;
                freeBlock->next->size = size;
                freeBlock->next = newBlock;
            }
            break;
        }
        freeBlock = freeBlock->next;
    }
    return addr;
}

/**
 * Free a block that was allocated using mem_pool_alloc.
 */
void mem_pool_free(struct MemoryPool *pool, void *addr) {
    struct MemoryBlock *block = (struct MemoryBlock *) ((u8 *) addr - sizeof(struct MemoryBlock));
    struct MemoryBlock *freeList = pool->freeList.next;

    if (pool->freeList.next == NULL) {
        pool->freeList.next = block;
        block->next = NULL;
    } else {
        if (block < pool->freeList.next) {
            if ((u8 *) pool->freeList.next == (u8 *) block + block->size) {
                block->size += freeList->size;
                block->next = freeList->next;
                pool->freeList.next = block;
            } else {
                block->next = pool->freeList.next;
                pool->freeList.next = block;
            }
        } else {
            while (freeList->next != NULL) {
                if (freeList < block && block < freeList->next) {
                    break;
                }
                freeList = freeList->next;
            }
            if ((u8 *) freeList + freeList->size == (u8 *) block) {
                freeList->size += block->size;
                block = freeList;
            } else {
                block->next = freeList->next;
                freeList->next = block;
            }
            if (block->next != NULL && (u8 *) block->next == (u8 *) block + block->size) {
                block->size = block->size + block->next->size;
                block->next = block->next->next;
            }
        }
    }
}

void *alloc_display_list(u32 size) {
    // Both ends are Gfx-aligned. Check before rounding or subtracting an oversized request.
    s32 available = gGfxPoolEnd - (u8 *) gDisplayListHead;
    if (available < 0 || size > (u32) available) {
        return NULL;
    }
    gGfxPoolEnd -= ALIGN8(size);
    return gGfxPoolEnd;
}

static struct DmaTable *load_dma_table_address(u8 *srcAddr) {
    struct DmaTable *table = dynamic_dma_read(srcAddr, srcAddr + sizeof(u32), MEMORY_POOL_LEFT, 0, 0);
    u32 size = table->count * sizeof(struct OffsetSizePair) + sizeof(struct DmaTable)
               - sizeof(struct OffsetSizePair);
    main_pool_free(table);

    table = dynamic_dma_read(srcAddr, srcAddr + size, MEMORY_POOL_LEFT, 0, 0);
    table->srcAddr = srcAddr;
    return table;
}

void setup_dma_table_list(struct DmaHandlerList *list, void *srcAddr, void *buffer) {
    if (srcAddr != NULL) {
        list->dmaTable = load_dma_table_address(srcAddr);
    }
    list->currentAddr = NULL;
    list->bufTarget = buffer;
}

s32 load_patchable_table(struct DmaHandlerList *list, s32 index) {
    struct DmaTable *table = list->dmaTable;

    if ((u32) index < table->count) {
        u8 *addr = table->srcAddr + table->anim[index].offset;
        s32 size = table->anim[index].size;

        if (list->currentAddr != addr) {
            dma_read(list->bufTarget, addr, addr + size);
            list->currentAddr = addr;
            return TRUE;
        }
    }
    return FALSE;
}
