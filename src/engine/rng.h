#ifndef ENGINE_RNG_H
#define ENGINE_RNG_H

#include <PR/ultratypes.h>

enum RngStream {
    RNG_BOSS,
    RNG_ENEMY,
    RNG_GAMEPLAY,
    RNG_ENVIRONMENT,
    RNG_COSMETIC,
    RNG_STREAM_COUNT,
};

// Seed all streams together. Zero is a valid session seed, including for replays.
void rng_seed(u32 seed);
u32 rng_next(enum RngStream stream);
u16 rng_u16(enum RngStream stream);
f32 rng_float(enum RngStream stream);
// Uniform integer in [0, bound). A zero bound returns zero without drawing.
u32 rng_bounded(enum RngStream stream, u32 bound);
s32 rng_sign(enum RngStream stream);
f32 rng_centered(enum RngStream stream, f32 width);

// Existing particle, animation and sound callers use the cosmetic stream.
u16 random_u16(void);
f32 random_float(void);

#endif
