#ifndef BOWSER_THROW_H
#define BOWSER_THROW_H

#include "types.h"

// Query gCurrentObject's arena bounds using its position and floor state.
s32 bowser_check_fallen_off_stage(void);

// Pitch uses binary-angle units; spin uses binary-angle units per update.
// Write both required outputs as launch speeds in world units per update.
void bowser_throw_velocity(s16 pitch, s16 spin, f32 *forwardVel, f32 *velY);

// Return the nearest armed, tangible mine strictly inside the 3D range:
// 600 world units in Current fights, 800 in Original. Return NULL if none qualifies.
struct Object *bowser_throw_nearest_mine(struct Object *bowser);

// Advance the holding action's spin/latch state from this update's stick sample.
void bowser_update_spin(struct MarioState *m);

// Clear history on a fresh Bowser grab.
void bowser_throw_reset_history(void);

// Record the current release pose before the holding action updates spin/yaw.
// A NULL held object clears history; otherwise m must be holding Bowser.
void bowser_throw_record(struct MarioState *m);

// On throw input, apply an eligible one-update correction to the release pose.
// The holding action performs the throw after this call.
void bowser_throw_assist(struct MarioState *m);

#endif
