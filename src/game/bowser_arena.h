#ifndef BOWSER_ARENA_H
#define BOWSER_ARENA_H

#ifdef VERSION_EU
#define BOWSER_ARENA_FADE_FRAMES 25
#else
#define BOWSER_ARENA_FADE_FRAMES 30
#endif
#include "types.h"

// Bowser-triggered mine detonation calls this with bomb == gCurrentObject.
// Current Fight 3 uses the mine position to collapse a section and pulse spitters.
void bowser_arena_bomb_destroyed(struct Object *bomb);

// Call once when Bowser destroys his supporting platform to emit its landing wave.
void bowser_arena_platform_destroyed(struct Object *bowser);
// Advance the encounter when a bomb-hit landing reveals a new health total.
void bowser_arena_landed(struct Object *bowser);
// Called once per free Bowser update; owns the recurring enemy spawn clock.
void bowser_arena_update(struct Object *bowser);
// A thrown wave Bob-omb can interrupt Bowser without scoring a mine hit.
s32 bowser_arena_bobomb_hit(struct Object *bobomb);
// Call once per object update with obj == gCurrentObject. TRUE skips the normal
// behavior update; this function may initialize behavior before advancing the fade.
// It also retires an expired encounter Spiny before its normal behavior runs.
s32 bowser_arena_phase_in(struct Object *obj);
// Safe before and after movement: latches attack knockback until a safe landing.
void bowser_arena_recover_enemy(struct Object *obj);
// TRUE means arena coin policy handled the object, including a no-coin outcome.
// Repeated calls do not reroll the object's chance. FALSE leaves native coin
// handling to the caller.
s32 bowser_arena_try_drop_coin(struct Object *obj);

// Pass a virtual behavior address and the original asset/model reference.
// Matching Fight 3 references map to resident arena assets; others retain their input value.
void *bowser_arena_actor_asset(const BehaviorScript *behavior, const void *asset);
ModelID32 bowser_arena_actor_model(const BehaviorScript *behavior, ModelID32 model);

// Area-local model slots registered by the Fight 3 level script.
#define BOWSER_ARENA_MODEL_BULLY 0x20
#define BOWSER_ARENA_MODEL_LAKITU 0x21
#define BOWSER_ARENA_MODEL_SPINY_BALL 0x22
#define BOWSER_ARENA_MODEL_SPINY 0x23
#define BOWSER_ARENA_MODEL_MR_I 0x24
#define BOWSER_ARENA_MODEL_MR_I_IRIS 0x25
#define BOWSER_ARENA_MODEL_BOO 0x26
#define BOWSER_ARENA_MODEL_SNUFIT 0x27
#endif
