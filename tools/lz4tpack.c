// Written by aglab2

#define LZ4_HC_STATIC_LINKING_ONLY
#include "lz4hc.c"

#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define COMPRESSION_LEVEL LZ4HC_CLEVEL_MAX

#ifdef DEBUG
#define LOG(...) printf(__VA_ARGS__)
#else
#define LOG(...)
#endif

#ifdef STATS
#define STAT(...) printf(__VA_ARGS__)
#else
#define STAT(...)
#endif

int LZ4T_distanceMax = 65535;
uint32_t LZ4T_hashMask = 0xffffffffU;
int LZ4T_minMatch = 4;

#define LZ4T_IS_SHORT_OFFSET (4096 == LZ4T_distanceMax)

// Control words and offsets are big endian. A short offset reserves its high
// nibble for the next control code. Either field can start at an odd address.
static void *sCurrentNibblePendingOutputPtr;
static uint32_t sCurrentNibble;
static unsigned sCurrentNibbleShift;
static BYTE *sDeferredNibblePtr;

static uint32_t bigEndian32(uint32_t value) {
    return LZ4_isLittleEndian() ? __builtin_bswap32(value) : value;
}

static void LZ4T_resetGlobals(void *firstWord) {
    sCurrentNibblePendingOutputPtr = firstWord;
    sCurrentNibble = 0;
    sCurrentNibbleShift = 8;
    sDeferredNibblePtr = NULL;
}

#define TINY_LITERAL_LIMIT 21
#define TINY_MINMATCH (MINMATCH - 1)
#define TINY_MATCH_LIMIT (6 + TINY_MINMATCH)
#define TINY_MATCH_LIMIT_EX (14 + TINY_MINMATCH)

static void LZ4T_flushWord(void) {
    uint32_t word = bigEndian32(sCurrentNibble);
    memcpy(sCurrentNibblePendingOutputPtr, &word, sizeof(word));
}

LZ4_FORCE_INLINE void LZ4T_pushNibble(BYTE **output, uint32_t nibble) {
    LOG("Pushing nibble: %x\n", nibble);
    if (sDeferredNibblePtr != NULL) {
        *sDeferredNibblePtr |= nibble << 4;
        sDeferredNibblePtr = NULL;
        return;
    }
    if (sCurrentNibbleShift == 0) {
        LZ4T_flushWord();
        sCurrentNibblePendingOutputPtr = *output;
        *output += 4;
        sCurrentNibble = 0;
        sCurrentNibbleShift = 8;
    }
    sCurrentNibbleShift--;
    sCurrentNibble |= nibble << (sCurrentNibbleShift * 4);
}

LZ4_FORCE_INLINE void LZ4T_encodeBitLen(BYTE **output, unsigned length) {
    do {
        BYTE byte = length & 0x7f;
        length >>= 7;
        *(*output)++ = length ? byte | 0x80 : byte;
    } while (length != 0);
}

// Literal bytes and match data each fit in the input length. Allow one
// additional nibble per input byte, a partial control word and the terminator.
int LZ4_compressBound(int size) {
    // LZ4HC also stores the cost of a run in a signed int counting nibbles.
    if (size < 0 || size > (INT_MAX - 32) / 2) {
        return 0;
    }
    return size + (size + 1) / 2 + 8;
}

// Runs of seven literals can be followed by another literal. Other runs
// promise a match, leaving the full next nibble available for its length.
static int LZ4T_matchLimit(size_t literals) {
    if (literals <= TINY_LITERAL_LIMIT && literals % 7 == 0) {
        return TINY_MATCH_LIMIT;
    }
    return TINY_MATCH_LIMIT_EX;
}

static void LZ4T_encodeLiterals(BYTE **output, const BYTE *src, size_t length) {
    if (length > TINY_LITERAL_LIMIT) {
        LZ4T_pushNibble(output, 8);
        LZ4T_encodeBitLen(output, length - TINY_LITERAL_LIMIT - 1);
        memcpy(*output, src, length);
        *output += length;
        return;
    }

    while (length != 0) {
        size_t count = length > 7 ? 7 : length;
        LZ4T_pushNibble(output, 8 | count);
        memcpy(*output, src, count);
        *output += count;
        src += count;
        length -= count;
    }
}

LZ4_FORCE_INLINE int LZ4HC_encodeSequence(const BYTE **input, BYTE **output, const BYTE **anchor,
                                          int matchLength, int offset, limitedOutput_directive limit,
                                          BYTE *end) {
    size_t length = *input - *anchor;
    int matchLimit = LZ4T_matchLimit(length);
    assert(offset > 0 && offset <= LZ4_DISTANCE_MAX);
    assert(matchLength >= MINMATCH);
    // This packer always supplies LZ4_compressBound bytes. The generic LZ4
    // partial-output path would emit a different format.
    if (limit != notLimited || length > (size_t) (end - *output)) {
        return 1;
    }
    LZ4T_encodeLiterals(output, *anchor, length);
    int code = matchLength > matchLimit ? matchLimit + 1 : matchLength;
    LZ4T_pushNibble(output, code - TINY_MINMATCH);

    BYTE *out = *output;
    if (LZ4T_IS_SHORT_OFFSET) {
        sDeferredNibblePtr = out;
    }
    out[0] = (offset - 1) >> 8;
    out[1] = offset - 1;
    *output += 2;
    if (matchLength > matchLimit) {
        LZ4T_encodeBitLen(output, matchLength - matchLimit - 1);
    }
    *input += matchLength;
    *anchor = *input;
    return 0;
}

int LZ4T_lastLiterals(const BYTE **input, BYTE **output, const BYTE **anchor,
                      limitedOutput_directive limit, BYTE *end, size_t length) {
    if (limit != notLimited || length > (size_t) (end - *output)) {
        fprintf(stderr, "LZ4T requires a full output buffer\n");
        exit(EXIT_FAILURE);
    }
    LZ4T_encodeLiterals(output, *anchor, length);
    LZ4T_flushWord();
    sCurrentNibblePendingOutputPtr = NULL;
    if (end - *output < 4) {
        fprintf(stderr, "No room for the LZ4T terminator\n");
        exit(EXIT_FAILURE);
    }
    memset(*output, 0, 4);
    *output += 4;
    *input = *anchor + length;
    return 0;
}

// LZ4HC prices are measured in nibbles, including two per length-extension byte.
LZ4_FORCE_INLINE int LZ4T_bitCodePrice(unsigned length) {
    int price = 0;
    do {
        price += 2;
        length >>= 7;
    } while (length != 0);
    return price;
}

LZ4_FORCE_INLINE int LZ4HC_literalsPrice(int const litlen) {
    int price = litlen * 2;
    assert(litlen >= 0);
    if (litlen > TINY_LITERAL_LIMIT) {
        int len = litlen - TINY_LITERAL_LIMIT - 1;
        price += 1 + LZ4T_bitCodePrice(len);
    } else {
        price += (litlen + 6) / 7;
    }
    return price;
}

LZ4_FORCE_INLINE int LZ4HC_sequencePrice(int litlen, int mlen) {
    int price = 4; // 16-bit offset is 4 nibbles
    assert(litlen >= 0);
    assert(mlen >= MINMATCH);

    price += LZ4HC_literalsPrice(litlen);
    // Short offsets carry the next nibble at no extra cost.
    if (!LZ4T_IS_SHORT_OFFSET) {
        price += 1;
    }
    int tinyMatchLimit = LZ4T_matchLimit(litlen);
    if (mlen > tinyMatchLimit) {
        int len = mlen - tinyMatchLimit - 1;
        price += LZ4T_bitCodePrice(len);
    }
    return price;
}

// Verify each candidate independently of the encoder's current match and offset modes.
struct SizedBuffer {
    void *buffer;
    size_t size;
};

static void failVerification(const char *reason) {
    fprintf(stderr, "LZ4T verification failed: %s\n", reason);
    exit(EXIT_FAILURE);
}

static const BYTE *takeBytes(struct SizedBuffer *data, size_t count) {
    if (count > data->size) {
        failVerification("truncated block");
    }
    const BYTE *bytes = data->buffer;
    data->buffer = (BYTE *) data->buffer + count;
    data->size -= count;
    return bytes;
}

static uint32_t readWord(struct SizedBuffer *data) {
    const BYTE *p = takeBytes(data, 4);
    return ((uint32_t) p[0] << 24) | ((uint32_t) p[1] << 16) | ((uint32_t) p[2] << 8) | p[3];
}

static size_t readLength(struct SizedBuffer *in, size_t base, size_t available, int *extensions) {
    size_t value = 0;
    for (unsigned shift = 0; shift <= 28; shift += 7) {
        BYTE byte = *takeBytes(in, 1);
        if (shift == 28 && byte > 15) {
            failVerification("length overflow");
        }
        value |= (size_t) (byte & 0x7f) << shift;
        if (byte < 0x80) {
            if (base > available || value > available - base) {
                failVerification("run exceeds original size");
            }
            return base + value;
        }
        (*extensions)++;
    }
    failVerification("unterminated length");
    return 0;
}

static void LZ4T_verify(const struct SizedBuffer *orig, const struct SizedBuffer *compressed) {
    struct SizedBuffer in = *compressed;
    const BYTE *magic = takeBytes(&in, 4);
    size_t size = readWord(&in);
    const BYTE *mode = takeBytes(&in, 4);
    bool shortOffset = mode[0] == 0x0f;
    unsigned minMatch = mode[1];
    if (size != orig->size || (mode[0] != 0 && !shortOffset) || (minMatch != 2 && minMatch != 3)
        || magic[0] != 'L' || magic[1] != 'Z' || magic[2] != '1' + minMatch
        || magic[3] != 'T' + shortOffset) {
        failVerification("invalid block header");
    }

    // All earlier bytes have already matched the original. A back-reference
    // must reproduce that same pattern, including overlapping repeats.
    const BYTE *src = orig->buffer;
    size_t produced = 0;
    uint32_t nibbles = 0;
    struct {
        int literals, largeLiterals, literalExtensions;
        int matches, largeMatches, matchExtensions;
        int extendedMatches, afterShortLiterals;
    } stats = { 0 };
    for (;;) {
        if (nibbles == 0) {
            nibbles = readWord(&in);
            if (nibbles == 0) {
                break;
            }
        }

        unsigned limit = 7;
        if (nibbles & 0x80000000u) {
            stats.literals++;
            size_t length = (nibbles >> 28) & 7;
            if (length == 0) {
                stats.largeLiterals++;
                length =
                    readLength(&in, TINY_LITERAL_LIMIT + 1, size - produced, &stats.literalExtensions);
            } else if (length != 7) {
                stats.afterShortLiterals++;
            }
            const BYTE *literal = takeBytes(&in, length);
            if (length > size - produced || memcmp(src + produced, literal, length) != 0) {
                failVerification("literal mismatch");
            }
            produced += length;
            nibbles <<= 4;
            if (length == 7) {
                continue;
            }
            if (nibbles == 0) {
                nibbles = readWord(&in);
                if (nibbles == 0) {
                    break;
                }
            }
            stats.extendedMatches++;
            limit = 15;
        }

        stats.matches++;
        const BYTE *word = takeBytes(&in, 2);
        unsigned packed = (word[0] << 8) | word[1];
        size_t offset = (shortOffset ? packed & 0xfff : packed) + 1;
        unsigned code = nibbles >> 28;
        size_t length = minMatch + code;
        if (code == limit) {
            stats.largeMatches++;
            length = readLength(&in, length, size - produced, &stats.matchExtensions);
        }
        if (offset > produced || length > size - produced
            || memcmp(src + produced, src + produced - offset, length) != 0) {
            failVerification("match mismatch");
        }
        produced += length;
        if (shortOffset) {
            nibbles = (nibbles & 0x0fffffffu) | ((uint32_t) (packed & 0xf000) << 16);
        } else {
            nibbles <<= 4;
        }
    }
    if (produced != size || in.size != 0) {
        failVerification("incorrect block length");
    }
    STAT("Literals: %d (%d large, %d gigantic)\n", stats.literals, stats.largeLiterals,
         stats.literalExtensions);
    STAT("Matches: %d (%d large, %d gigantic)\n", stats.matches, stats.largeMatches,
         stats.matchExtensions);
    STAT("Ex matches: %d (%d after !7)\n", stats.extendedMatches, stats.afterShortLiterals);
}

struct LZ4T_BlockHeader {
    uint8_t magicHeader[4];
    uint32_t srcSize;
    uint8_t shortOffsetMode;
    uint8_t minMatch;
    uint16_t stub;
    uint32_t firstNibble;
};
_Static_assert(sizeof(struct LZ4T_BlockHeader) == 16, "LZ4T header must match both N64 decoders");

static void LZ4T_fillHeader(struct LZ4T_BlockHeader *header, int srcSize, uint32_t firstNibble,
                            bool isShortOffset, uint8_t minMatch) {
    header->magicHeader[0] = 'L';
    header->magicHeader[1] = 'Z';
    header->magicHeader[2] = '0' + minMatch;
    header->magicHeader[3] = 'T' + isShortOffset;
    header->srcSize = bigEndian32(srcSize);
    header->shortOffsetMode = isShortOffset ? 0xf : 0;
    header->minMatch = minMatch - 1;
    header->stub = 0;
    header->firstNibble = firstNibble;
}

static struct SizedBuffer LZ4T_doCompress(const char *src, int srcSize) {
    int capacity = LZ4_compressBound(srcSize);
    uint32_t firstNibble;
    LZ4T_resetGlobals(&firstNibble);
    char *dst = malloc(sizeof(struct LZ4T_BlockHeader) + capacity);
    LZ4_streamHC_t *state = LZ4_createStreamHC();
    if (dst == NULL || state == NULL) {
        fprintf(stderr, "Cannot allocate LZ4T compression buffers\n");
        exit(EXIT_FAILURE);
    }
#ifdef FAVOR_DECOMPRESSION_SPEED
    LZ4_favorDecompressionSpeed(state, 1);
#endif
    LZ4_setCompressionLevel(state, COMPRESSION_LEVEL);
    int compSize =
        LZ4_compress_HC_continue(state, src, dst + sizeof(struct LZ4T_BlockHeader), srcSize, capacity);
    LZ4_freeStreamHC(state);
    if (compSize <= 0 || sCurrentNibblePendingOutputPtr != NULL) {
        fprintf(stderr, "LZ4T compression failed\n");
        exit(EXIT_FAILURE);
    }

    LZ4T_fillHeader((struct LZ4T_BlockHeader *) dst, srcSize, firstNibble, LZ4T_IS_SHORT_OFFSET,
                    MINMATCH);

    return (struct SizedBuffer){ dst, compSize + sizeof(struct LZ4T_BlockHeader) };
}

static void LZ4T_setOffsetMode(bool isShort) {
    LZ4T_distanceMax = isShort ? 4096 : 65535;
}

static void LZ4T_setMinMatchMode(bool isShort) {
    if (isShort) {
        LZ4T_hashMask = 0x00ffffffU;
        LZ4T_minMatch = 3;
    } else {
        LZ4T_hashMask = 0xffffffffU;
        LZ4T_minMatch = 4;
    }
}

static struct SizedBuffer LZ4T_compress(const struct SizedBuffer *data) {
    struct SizedBuffer best = { NULL, SIZE_MAX };

    for (int i = 0; i < 4; i++) {
        LZ4T_setMinMatchMode(!!(i & 1));
        LZ4T_setOffsetMode(!!(i & 2));
        struct SizedBuffer newCandidate = LZ4T_doCompress(data->buffer, data->size);
        STAT("Compressed to %zu bytes with minMatch=%d, isShortOffset=%d\n", newCandidate.size,
             MINMATCH, LZ4T_IS_SHORT_OFFSET);

        LZ4T_verify(data, &newCandidate);

        // On equal sizes, retain the later mode to keep the established stream encoding.
        if (newCandidate.size <= best.size) {
            free(best.buffer);
            best = newCandidate;
        } else {
            free(newCandidate.buffer);
        }
    }

    return best;
}

static struct SizedBuffer readFile(const char *filename) {
    FILE *in = fopen(filename, "rb");
    if (in == NULL || fseek(in, 0, SEEK_END) != 0) {
        perror(filename);
        exit(EXIT_FAILURE);
    }
    long size = ftell(in);
    if (size <= 0 || size > INT_MAX || LZ4_compressBound((int) size) == 0) {
        fprintf(stderr, "Invalid LZ4T file size for '%s': %ld\n", filename, size);
        exit(EXIT_FAILURE);
    }
    if (fseek(in, 0, SEEK_SET) != 0) {
        perror(filename);
        exit(EXIT_FAILURE);
    }
    char *buffer = malloc(size);
    if (buffer == NULL) {
        fprintf(stderr, "Cannot allocate %ld bytes for '%s'\n", size, filename);
        exit(EXIT_FAILURE);
    }
    size_t count = fread(buffer, 1, size, in);
    if (fclose(in) != 0 || count != (size_t) size) {
        fprintf(stderr, "Failed to read '%s'\n", filename);
        exit(EXIT_FAILURE);
    }
    return (struct SizedBuffer){ buffer, size };
}

static void writeFile(const char *filename, struct SizedBuffer data) {
    FILE *out = fopen(filename, "wb");
    if (out == NULL) {
        perror(filename);
        exit(EXIT_FAILURE);
    }
    size_t count = fwrite(data.buffer, 1, data.size, out);
    if (fclose(out) != 0 || count != data.size) {
        fprintf(stderr, "Failed to write '%s'\n", filename);
        exit(EXIT_FAILURE);
    }
}

int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Usage: %s SRC_PATH DST_PATH\n", argv[0]);
        return EXIT_FAILURE;
    }

    struct SizedBuffer src = readFile(argv[1]);
    struct SizedBuffer packed = LZ4T_compress(&src);
    writeFile(argv[2], packed);
    free(packed.buffer);

    struct SizedBuffer saved = readFile(argv[2]);
    LZ4T_verify(&src, &saved);
    free(saved.buffer);
    free(src.buffer);
    return 0;
}
