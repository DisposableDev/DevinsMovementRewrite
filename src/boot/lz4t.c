#ifdef LZ4T

#include "lz4t.h"

#include "macros.h"

// A zero nibble word terminates the stream.
static inline int lz4t_load_fresh_nibbles(uint32_t *nibbles, const uint8_t *restrict *inbuf) {
    if (*nibbles == 0) {
        *nibbles = GET_UNALIGNED4(*inbuf);
        if (*nibbles == 0) {
            return 1;
        }
        *inbuf += 4;
    }
    return 0;
}

// The final limit is a KSEG0 address outside the input allocation.
static inline void lz4t_dma_check(const uint8_t *check, uintptr_t *limit, struct DMAAsyncCtx *ctx) {
    if ((uintptr_t) check > *limit) {
        *limit = dma_async_ctx_read(ctx);
    }
}

OPTIMIZE_OS void lz4t_unpack_slow(const uint8_t *restrict inbuf, uint8_t *restrict dst,
                                  struct DMAAsyncCtx *ctx) {
    uint32_t shortOffsetMask = (uint32_t) inbuf[8] << 28;
    int matchMin = inbuf[9];
    uint32_t nibbles = *(const uint32_t *) (inbuf + 12);
    uintptr_t dmaLimit = (uintptr_t) inbuf;
    inbuf += 16;
    while (1) {
        lz4t_dma_check(inbuf, &dmaLimit, ctx);
        int matchLim = 7;

        if (lz4t_load_fresh_nibbles(&nibbles, &inbuf)) {
            return;
        }

        int len = (nibbles >> 28) & 7;

        // The top bit of each nibble marks literals. A zero length uses an extension.
        if (nibbles & 0x80000000u) {
            if (len != 0) {
                // Scratch and destination include padding for the final eight-byte copy.
                const uint64_t data = GET_UNALIGNED8(inbuf);
                inbuf += len;
                PUT_UNALIGNED8(data, dst);
                dst += len;

                // A full seven-byte run can be followed by another literal.
                if (len == matchLim) {
                    nibbles <<= 4;
                    continue;
                }
            } else {
                // Runs longer than 21 bytes store the excess over 22 in seven-bit groups.
                int shift = 0;
                while (1) {
                    int8_t next = *(int8_t *) (inbuf);
                    inbuf++;
                    len |= (next & 0x7f) << shift;
                    shift += 7;
                    if (next >= 0) {
                        break;
                    }
                }

                len += 22;
                const uint8_t *copySrc = inbuf;
                inbuf += len;
                do {
                    lz4t_dma_check(copySrc, &dmaLimit, ctx);
                    const uint64_t data = GET_UNALIGNED8(copySrc);
                    copySrc += 8;
                    PUT_UNALIGNED8(data, dst);
                    dst += 8;
                    len -= 8;
                } while (len > 0);
                dst += len;
            }

            // Only a match can follow, so all four bits now encode the length.
            nibbles <<= 4;
            if (lz4t_load_fresh_nibbles(&nibbles, &inbuf)) {
                return;
            }

            matchLim = 15;
            lz4t_dma_check(inbuf, &dmaLimit, ctx);
            len = nibbles >> 28;
        }

        uint32_t matchCombo = GET_UNALIGNED4(inbuf);
        inbuf += 2;
        int matchOffset = matchCombo >> 16;

        if (shortOffsetMask) {
            // A 12-bit offset carries the next control nibble in its high bits.
            matchOffset &= 0xfff;
            nibbles &= ~0xf0000000;
            nibbles |= (matchCombo & shortOffsetMask);
        } else {
            nibbles <<= 4;
        }
        matchOffset += 1;

        int matchLen = matchMin + len;
        if (matchLim == len) {
            // The offset lookahead already contains the first length-extension byte.
            u8 next = (matchCombo >> 8) & 0xff;
            int exLen = next & 0x7f;
            int shift = 7;
            inbuf++;
            while (next & 0x80) {
                next = *inbuf;
                inbuf++;
                exLen |= (next & 0x7f) << shift;
                shift += 7;
            }

            matchLen += exLen;
        }

        const uint8_t *copySrc = dst - matchOffset;
        if (matchOffset > matchLen || matchOffset >= 8) {
            do {
                const uint64_t data = GET_UNALIGNED8(copySrc);
                copySrc += 8;
                PUT_UNALIGNED8(data, dst);
                dst += 8;
                matchLen -= 8;
            } while (matchLen > 0);
            dst += matchLen;
        } else if (matchOffset == 1) {
            // Expand a repeated byte to a word without a 64-bit multiply.
            uint32_t data = *copySrc;
            data |= data << 8;
            data |= data << 16;
            do {
                PUT_UNALIGNED4(data, dst);
                dst += 4;
                matchLen -= 4;
            } while (matchLen > 0);
            dst += matchLen;
        } else {
            // Short overlapping matches consume bytes written earlier in this run.
            do {
                *dst++ = *copySrc++;
                matchLen--;
            } while (matchLen > 0);
        }
    }
}

#endif
