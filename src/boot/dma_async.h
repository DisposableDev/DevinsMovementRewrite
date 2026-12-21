#pragma once

#include "types.h"

// The PI manager is running before the main thread starts. Its command queue
// can fill during an audio burst. A rejected request has no completion message.
// Use this for valid transfers whose callers must wait or advance the stream.
static inline void dma_submit(OSIoMesg *message, s32 priority, s32 direction, uintptr_t devAddr,
                              void *vAddr, u32 size, OSMesgQueue *queue) {
    while (osPiStartDma(message, priority, direction, devAddr, vAddr, size, queue) != 0) {
        osYieldThread();
    }
}

struct DMAAsyncCtx {
    u8 *srcStart;
    u8 *dest;
    u32 size;
};

// Starts the first DMA for a nonempty compressed payload.
void dma_async_ctx_init(struct DMAAsyncCtx *ctx, u8 *dest, u8 *srcStart, u8 *srcEnd);

// Waits for the previous DMA, then starts the next block if one remains.
// Returns the input address limit used by both LZ4T decoders.
uintptr_t dma_async_ctx_read(struct DMAAsyncCtx *ctx);
