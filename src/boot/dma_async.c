#include "dma_async.h"

#include "game/main.h"

// Both LZ4T decoders read ahead. Stop them one cache line before the pending block.
static uintptr_t dma_async_start_block(struct DMAAsyncCtx *ctx) {
    uintptr_t limit = (uintptr_t) ctx->dest - 16;
    u32 size = MIN(ctx->size, 0x1000);
    dma_submit(&gDmaIoMesg, OS_MESG_PRI_NORMAL, OS_READ, (uintptr_t) ctx->srcStart, ctx->dest, size,
               &gDmaMesgQueue);
    ctx->dest += size;
    ctx->srcStart += size;
    ctx->size -= size;
    return limit;
}

void dma_async_ctx_init(struct DMAAsyncCtx *ctx, u8 *dest, u8 *srcStart, u8 *srcEnd) {
    ctx->srcStart = srcStart;
    ctx->dest = dest;
    ctx->size = ALIGN16(srcEnd - srcStart);
    osInvalDCache(dest, ctx->size);
    dma_async_start_block(ctx);
}

uintptr_t dma_async_ctx_read(struct DMAAsyncCtx *ctx) {
    osRecvMesg(&gDmaMesgQueue, &gMainReceivedMesg, OS_MESG_BLOCK);
    if (ctx->size == 0) {
        // One past the 8 MiB KSEG0 window. Both decoders stop waiting for DMA.
        return 0x80800000u;
    }

    return dma_async_start_block(ctx);
}
