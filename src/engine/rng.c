#include "rng.h"

// Title screen and attract demos have deterministic state before file selection.
static u32 sRngStates[RNG_STREAM_COUNT] = {
    0x243f6a88u, 0x85a308d3u, 0x13198a2eu, 0x03707344u, 0xa4093822u,
};

// Finalizer from MurmurHash3. Each step is invertible and maps zero to zero.
static u32 rng_mix(u32 x) {
    x ^= x >> 16;
    x *= 0x85ebca6bu;
    x ^= x >> 13;
    x *= 0xc2b2ae35u;
    return x ^ (x >> 16);
}

void rng_seed(u32 seed) {
    const u32 stride = 0x9e3779b9u;
    for (u32 i = 0; i < RNG_STREAM_COUNT; i++) {
        u32 key = seed + i * stride;
        // Reserve one additional key so no stream starts at zero or shares another's key.
        sRngStates[i] = rng_mix(key != 0 ? key : seed + RNG_STREAM_COUNT * stride);
    }
}

u32 rng_next(enum RngStream stream) {
    u32 x = sRngStates[stream];
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    sRngStates[stream] = x;
    return x;
}

u32 rng_bounded(enum RngStream stream, u32 bound) {
    if (bound == 0) {
        return 0;
    }

    // Multiply-high sampling. Xorshift visits 1..UINT32_MAX, excluding zero.
    // Reject low products below 2^32 % bound, or below bound for powers of two
    // to account for the missing zero. Only the rare low products need division.
    u64 product;
    do {
        product = (u64) rng_next(stream) * bound;
    } while ((u32) product < bound && (u32) product <= 0xffffffffu % bound);
    return (u32) (product >> 32);
}

u16 rng_u16(enum RngStream stream) {
    return rng_bounded(stream, 0x10000u);
}

f32 rng_float(enum RngStream stream) {
    // A binary32 represents all 24-bit integers exactly. Never round up to 1.
    return (s32) (rng_next(stream) >> 8) * (1.0f / 16777216.0f);
}

s32 rng_sign(enum RngStream stream) {
    return rng_bounded(stream, 2) ? 1 : -1;
}

f32 rng_centered(enum RngStream stream, f32 width) {
    return rng_float(stream) * width - width * 0.5f;
}

u16 random_u16(void) {
    return rng_u16(RNG_COSMETIC);
}

f32 random_float(void) {
    return rng_float(RNG_COSMETIC);
}
