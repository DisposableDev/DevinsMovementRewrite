#ifndef MARIO_ACTIONS_OBJECT_H
#define MARIO_ACTIONS_OBJECT_H

#include <PR/ultratypes.h>

#include "types.h"

enum ActionStatesPickingUp { // act_picking_up, act_picking_up_bowser
    ACT_STATE_PICKING_UP_GRAB,
    ACT_STATE_PICKING_UP_HOLDING
};

// Complete an ordinary post-movement punch grab without another ground step.
// TRUE keeps the immediate dispatch required by Bowser's separate pickup.
s32 mario_finish_punch_lunge_grab(struct MarioState *m);
s32 mario_execute_object_action(struct MarioState *m);

#endif // MARIO_ACTIONS_OBJECT_H
