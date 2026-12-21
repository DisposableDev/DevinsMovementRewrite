#ifndef MARIO_ACTIONS_MOVING
#define MARIO_ACTIONS_MOVING

#include <PR/ultratypes.h>

#include "types.h"

// Apply slide contacts and animation; collisions can change the current action.
void common_slide_action(struct MarioState *m, u32 endAction, u32 airAction, s32 animation);
// Resolve a dive or slide-kick rollout request against the current support surface.
s32 try_slide_rollout(struct MarioState *m);

enum WalkSpeeds {
    WALK_SPEED_START_TIPTOE,
    WALK_SPEED_TIPTOE,
    WALK_SPEED_WALKING,
    WALK_SPEED_RUNNING,
};

enum HoldWalkSpeeds {
    HOLD_WALK_SPEED_SLOW,
    HOLD_WALK_SPEED_WALKING,
    HOLD_WALK_SPEED_RUN,
};

enum ActionStatesWalking { // act_walking
    ACT_STATE_WALKING_NO_WALL,
    ACT_STATE_WALKING_REACH_WALL
};

#define GROUND_TWIRL_IMMUNE_REBOUND_STATE 1 // Faster harmless soft knockback.
#define GROUND_TWIRL_TARGET_SPEED 40.0f
#define DIVE_SLIDE_ATTACK_FRAMES 2
#define ACT_ARG_GROUND_SPEED_FROM_ROLLOUT 1
#define ACT_ARG_GROUND_SPEED_FROM_LANDING 2
// Walking also stores 16-bit wall-facing angles in its argument.
#define ACT_ARG_WALKING_TURN_FROM_PUNCH 0x10000

// Speed-trial toggle; effective only while debug options are active.
extern u8 gDebugFastWalk;

enum ActionStatesPushOrSidleWall { // push_or_sidle_wall
    ACT_STATE_PUSH_OR_SIDLE_WALL_PUSHING,
    ACT_STATE_PUSH_OR_SIDLE_WALL_SIDLING
};

// Ground speed updates require a valid floor. The action dispatcher skips out-of-bounds
// frames and shell riding substitutes the water surface when it is above the floor.
void apply_slope_accel(struct MarioState *m);
// Apply terrain-scaled deceleration, then slope acceleration.
// TRUE reports zero reached before slope acceleration, not necessarily final rest.
s32 apply_slope_decel(struct MarioState *m, f32 decelCoef);
// TRUE means forward speed was zeroed below stopSpeed on a non-slope floor.
// stopSpeed is a magnitude in world units per gameplay update.
s32 update_sliding(struct MarioState *m, f32 stopSpeed);
// Apply neutral drag and sand/wind updates; TRUE reports zero reached by drag.
s32 update_decelerating_speed(struct MarioState *m);
// Apply neutral coasting and collision; return a GROUND_STEP_* result.
s32 coasting_ground_step(struct MarioState *m);
void update_walking_speed(struct MarioState *m);
// Speeds use world units per gameplay update; the minimum applies to nonnegative carry.
// Normal walking preserves overspeed. Other actions honor maximumSpeed unless speed limits
// are disabled. Slope acceleration runs after these limits.
void update_walking_speed_with_minimum(struct MarioState *m, f32 minimumSpeed, f32 maximumSpeed);
void slide_bonk(struct MarioState *m, u32 fastAction, u32 slowAction);
s32 start_ground_crouch_attack(struct MarioState *m, u32 punchAction);
// Handle eligible attack input; TRUE means the current action was replaced.
s32 check_ground_dive_or_punch(struct MarioState *m);

void play_step_sound(struct MarioState *m, s16 frame1, s16 frame2);
s32 mario_execute_moving_action(struct MarioState *m);

#endif // MARIO_ACTIONS_MOVING
