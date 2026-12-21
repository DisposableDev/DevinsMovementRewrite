#ifndef MARIO_NEW_BROTHER_H
#define MARIO_NEW_BROTHER_H

#include "types.h"
#include "mario_render_pose.h"

#define NEW_BROTHER_BELLY_JUMP_FRAMES 6
#define NEW_BROTHER_IDLE_SLEEP_FRAMES (3 * 30 + 1)
#define NEW_BROTHER_HARD_LANDING_SPEED 55.0f
#define NEW_BROTHER_BELLY_SLAM_HEIGHT 600.0f
#define NEW_BROTHER_PUNCH_EXPLOSION 2
#define NEW_BROTHER_POUND_SPEED 100.0f
#define ACT_ARG_WALL_KICK_NEW_BROTHER 0x10
#define ACT_ARG_FORWARD_ROLLOUT_NEW_BROTHER_BOUNCE 4

void mario_new_brother_reset(void);
// Called once after movement. Rendering only reads the spring and clap pose.
void mario_new_brother_update(struct MarioState *m);
void mario_new_brother_clap(struct MarioState *m, f32 strength);
s32 mario_new_brother_try_wavedash(struct MarioState *m);
s32 mario_new_brother_wavedash(struct MarioState *m);
s32 mario_new_brother_try_belly_landing(struct MarioState *m);
s32 mario_new_brother_belly_slide(struct MarioState *m);
s32 mario_new_brother_try_pound_bounce(struct MarioState *m);
void mario_new_brother_wall_kick(struct MarioState *m);
void mario_new_brother_slide_kick_bounce(struct MarioState *m);
// Contact dispatch owns once-per-strike gating; this applies visual/stun feedback.
void mario_new_brother_attack_impact(struct MarioState *m);
void mario_new_brother_running_step(struct MarioState *m);
void mario_new_brother_breaststroke(struct MarioState *m);
// Samples the displayed animation, preserving gameplay animation data/clocks.
// FALSE leaves pose unchanged. TRUE installs shared scratch buffers, overwritten
// by the next successful call; consume the pose before sampling another draw.
s32 mario_new_brother_render_pose(struct AnimInfo *info, struct MarioRenderPose *pose);

#endif
