#ifdef LZ4T

#include "lz4t.h"

#include "game/main.h"
#include "macros.h"

// PI fills one window while the decoder reads the other. Far matches read the output.
struct Lz4tWindow {
    u8 *buffer;
    u8 *rom;
    u32 size;
    const u8 *cursor;
    const u8 *end;
    u32 limit;
    u32 pendingSize;
    u32 slot;
    s32 failed;
};

static void lz4t_window_start(struct Lz4tWindow *window, u32 slot) {
    u32 remaining = window->size - window->limit;
    u32 length = MIN(remaining, LZ4T_WINDOW_BYTES);
    window->pendingSize = length;
    if (length != 0) {
        u8 *target = window->buffer + slot * LZ4T_WINDOW_BYTES;
        osInvalDCache(target, ALIGN16(length));
        if (osPiStartDma(&gDmaIoMesg, OS_MESG_PRI_NORMAL, OS_READ,
                         (uintptr_t) (window->rom + window->limit), target, ALIGN16(length),
                         &gDmaMesgQueue)
            != 0) {
            window->pendingSize = 0;
            window->failed = TRUE;
        }
    }
}

static s32 lz4t_window_ready(struct Lz4tWindow *window) {
    if (window->cursor == window->end) {
        if (window->pendingSize == 0) {
            window->failed = TRUE;
            return 0;
        }
        osRecvMesg(&gDmaMesgQueue, &gMainReceivedMesg, OS_MESG_BLOCK);
        window->slot ^= 1;
        window->cursor = window->buffer + window->slot * LZ4T_WINDOW_BYTES;
        window->end = window->cursor + window->pendingSize;
        window->limit += window->pendingSize;
        lz4t_window_start(window, window->slot ^ 1);
    }
    return 1;
}

static u32 lz4t_window_byte(struct Lz4tWindow *window) {
    if (!lz4t_window_ready(window)) {
        return 0;
    }
    return *window->cursor++;
}

static u32 lz4t_window_word(struct Lz4tWindow *window) {
    if (lz4t_window_ready(window) && window->end - window->cursor >= 4) {
        u32 word = GET_UNALIGNED4(window->cursor);
        window->cursor += 4;
        return word;
    }
    u32 value = 0;
    for (s32 i = 0; i < 4; ++i) {
        value = (value << 8) | lz4t_window_byte(window);
    }
    return value;
}

static u32 lz4t_window_variable(struct Lz4tWindow *window) {
    u32 value = 0;
    for (u32 shift = 0; shift <= 28; shift += 7) {
        u32 byte = lz4t_window_byte(window);
        if (shift == 28 && byte > 0x0f) {
            break;
        }
        value |= (byte & 0x7f) << shift;
        if (byte < 0x80) {
            return value;
        }
    }
    window->failed = TRUE;
    return 0;
}

static s32 lz4t_window_literals(struct Lz4tWindow *window, u8 *dest, u32 length) {
    while (length != 0) {
        if (!lz4t_window_ready(window)) {
            return 0;
        }
        u32 count = MIN(length, (u32) (window->end - window->cursor));
        const u8 *src = window->cursor;
        window->cursor += count;
        length -= count;
        while (count >= 8) {
            PUT_UNALIGNED8(GET_UNALIGNED8(src), dest);
            src += 8;
            dest += 8;
            count -= 8;
        }
        while (count != 0) {
            *dest++ = *src++;
            count--;
        }
    }
    return 1;
}

static void lz4t_window_match(u8 *dest, u32 offset, u32 length) {
    const u8 *src = dest - offset;
    if (offset == 1) {
        u32 color = *src * 0x01010101u;
        while (length >= 4) {
            PUT_UNALIGNED4(color, dest);
            dest += 4;
            length -= 4;
        }
    } else if (offset >= 8) {
        while (length >= 8) {
            PUT_UNALIGNED8(GET_UNALIGNED8(src), dest);
            src += 8;
            dest += 8;
            length -= 8;
        }
    }
    while (length != 0) {
        *dest++ = *src++;
        length--;
    }
}

static s32 lz4t_window_unpack(struct Lz4tWindow *window, u8 *dest, u32 unpacked, u32 nibbles,
                              u32 shortMask, u32 matchMin) {
    u32 produced = 0;
    for (;;) {
        if (nibbles == 0) {
            nibbles = lz4t_window_word(window);
        }
        if (nibbles == 0) {
            return !window->failed && produced == unpacked;
        }

        u32 limit = 7;
        u32 length = (nibbles >> 28) & limit;
        if (nibbles & 0x80000000u) {
            if (length == 0) {
                length = lz4t_window_variable(window);
                if (length > 0xffffffffu - 22) {
                    return 0;
                }
                length += 22;
            }
            if (length > unpacked - produced
                || !lz4t_window_literals(window, dest + produced, length)) {
                return 0;
            }
            produced += length;
            nibbles <<= 4;
            if (length == limit) {
                continue;
            }
            if (nibbles == 0) {
                nibbles = lz4t_window_word(window);
            }
            if (nibbles == 0) {
                return !window->failed && produced == unpacked;
            }
            limit = 15;
            length = nibbles >> 28;
        }

        u32 rawOffset = lz4t_window_byte(window) << 8;
        rawOffset |= lz4t_window_byte(window);
        u32 offset = rawOffset;
        if (shortMask != 0) {
            offset &= 0xfff;
            nibbles = (nibbles & 0x0fffffffu) | ((rawOffset << 16) & shortMask);
        } else {
            nibbles <<= 4;
        }
        offset++;
        u32 matchLength = matchMin + length;
        if (length == limit) {
            u32 extra = lz4t_window_variable(window);
            if (extra > 0xffffffffu - matchLength) {
                return 0;
            }
            matchLength += extra;
        }
        if (window->failed || offset > produced || matchLength > unpacked - produced) {
            return 0;
        }
        lz4t_window_match(dest + produced, offset, matchLength);
        produced += matchLength;
    }
}

s32 lz4t_unpack_windowed(u8 *scratch, u8 *romStart, u8 *romEnd, u8 *dest, u32 size) {
    u32 nibbles = GET_UNALIGNED4(scratch + 12);
    u32 shortMask = (u32) scratch[8] << 28;
    u32 matchMin = scratch[9];
    struct Lz4tWindow window = {
        .buffer = scratch,
        .rom = romStart,
        .size = romEnd - romStart,
        .slot = 1,
    };
    // The first payload request can reuse the scratch header after its fields are read.
    lz4t_window_start(&window, 0);
    s32 ok = lz4t_window_unpack(&window, dest, size, nibbles, shortMask, matchMin);
    // Complete any prefetched request before the caller releases the scratch buffer.
    if (window.pendingSize != 0) {
        osRecvMesg(&gDmaMesgQueue, &gMainReceivedMesg, OS_MESG_BLOCK);
    }
    return ok;
}

#endif
