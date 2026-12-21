#pragma once

#define LZ4T_WINDOW_BYTES 4096
#define LZ4T_WINDOW_SCRATCH (2 * LZ4T_WINDOW_BYTES)
// The full-buffer decoders copy up to eight bytes at once at the stream tail.
#define LZ4T_WILD_COPY_PADDING 8

#include "dma_async.h"
#include "game/emutest.h"

extern void lz4t_unpack_slow(const uint8_t *restrict inbuf, uint8_t *restrict dst,
                             struct DMAAsyncCtx *ctx);
extern void lz4t_unpack_fast(const uint8_t *restrict inbuf, uint8_t *restrict dst,
                             struct DMAAsyncCtx *ctx);

// scratch contains the bank header; romStart points to the first payload byte.
s32 lz4t_unpack_windowed(u8 *scratch, u8 *romStart, u8 *romEnd, u8 *dest, u32 size);

static inline void lz4t_unpack(const uint8_t *restrict inbuf, uint8_t *restrict dst,
                               struct DMAAsyncCtx *ctx) {
    if (gIsConsole) {
        return lz4t_unpack_fast(inbuf, dst, ctx);
    } else {
        return lz4t_unpack_slow(inbuf, dst, ctx);
    }
}
