// Original encounter mechanics, adapted from local origin/master
// 8953c07aa4592d65ffc974b596c97ae42778a221. Shared safety/ownership code stays in the callers.

static s32 original_bowser_flame_should_despawn(s32 maxTime) {
    if (maxTime < o->oTimer) {
        return TRUE;
    }

    // Flames should despawn if they fall off the arena.
    if (o->oFloorType == SURFACE_BURNING) {
        return TRUE;
    }
    if (o->oFloorType == SURFACE_DEATH_PLANE) {
        return TRUE;
    }

    return FALSE;
}

static void original_bhv_flame_bowser_init(void) {
    o->oInteractionSubtype &= ~INT_SUBTYPE_BOWSER_ATTACK;
    o->oAnimState = (s32) (random_float() * 10.0f);
    o->oMoveAngleYaw = rng_u16(RNG_GAMEPLAY);
    o->oVelY = rng_bounded(RNG_GAMEPLAY, 5) == 0 ? 80.0f : 20.0f;
    o->oForwardVel = 10.0f;
    // Physics setup precedes init here; retain native post-script gravity.
    o->oGravity = -4.0f;
    o->oFlameScale = rng_float(RNG_GAMEPLAY) + 1.0f;
}

static void original_bhv_flame_large_burning_out_init(void) {
    o->oInteractionSubtype &= ~INT_SUBTYPE_BOWSER_ATTACK;
    o->oAnimState = (s32) (random_float() * 10.0f);
    o->oMoveAngleYaw = rng_u16(RNG_GAMEPLAY);
    o->oVelY = 10.0f;
    o->oForwardVel = 0.0f;
    o->oFlameScale = 7.0f;
}

static void original_bhv_flame_bowser_loop(void) {
    cur_obj_update_floor_and_move_standard(78);

    if (o->oVelY < -4.0f) {
        o->oVelY = -4.0f;
    }

    if (o->oAction == 0) {
        cur_obj_become_intangible();
        bowser_flame_move(FALSE);

        if (o->oMoveFlags & OBJ_MOVE_LANDED) {
            o->oAction++;
            if (cur_obj_has_behavior(bhvFlameLargeBurningOut)) {
                o->oFlameScale = 8.0f;
            } else {
                o->oFlameScale = rng_float(RNG_GAMEPLAY) * 2 + 6.0f;
            }
            o->oForwardVel = 0;
            o->oVelY = 0;
            o->oGravity = 0;
        }
    } else {
        cur_obj_become_tangible();

        if (o->oTimer > o->oFlameScale * 10 + 5.0f) {
            o->oFlameScale -= 0.15f;
            if (o->oFlameScale <= 0) {
                bowser_flame_despawn_with_preset(TRUE);
            }
        }
    }

    cur_obj_scale(o->oFlameScale);
    o->oGraphYOffset = o->header.gfx.scale[1] * 14.0f;
    bowser_flame_set_hitbox();
}

static void original_bhv_flame_moving_forward_growing_init(void) {
    o->oInteractionSubtype &= ~INT_SUBTYPE_BOWSER_ATTACK;
    o->oForwardVel = 30.0f;
    obj_translate_xz_gameplay(o, 80.0f);
    o->oAnimState = (s32) (random_float() * 10.0f);
    o->oFlameScale = 3.0f;
}

static void original_bhv_flame_moving_forward_growing_loop(void) {
    o->oFlameScale = o->oFlameScale + 0.5f;
    cur_obj_scale(o->oFlameScale);
    bowser_flame_set_hitbox();

    if (o->oMoveAnglePitch > 0x800) {
        o->oMoveAnglePitch -= 0x200;
    }

    cur_obj_set_pos_via_transform();
    cur_obj_update_floor_height();

    if (o->oFlameScale > 30.0f) {
        obj_mark_for_deletion(o);
    }

    if (o->oPosY < o->oFloorHeight) {
        o->oPosY = o->oFloorHeight;
        spawn_object(o, MODEL_RED_FLAME, bhvFlameBowser);
        obj_mark_for_deletion(o);
    }
}

static void original_bhv_flame_floating_landing_init(void) {
    o->oInteractionSubtype &= ~INT_SUBTYPE_BOWSER_ATTACK;
    o->oAnimState = (s32) (random_float() * 10.0f);
    o->oMoveAngleYaw = rng_u16(RNG_GAMEPLAY);
    if (o->oBehParams2ndByte != 0) {
        o->oForwardVel = rng_float(RNG_GAMEPLAY) * 5.0f;
    } else {
        o->oForwardVel = rng_float(RNG_GAMEPLAY) * 70.0f;
    }
    o->oVelY = rng_float(RNG_GAMEPLAY) * 20.0f;
    o->oGravity = -1.0f;
    o->oFlameSpeedTimerOffset = rng_float(RNG_GAMEPLAY) * 64.0f;
}

static void original_bhv_flame_floating_landing_loop(void) {
    cur_obj_update_floor_and_move_standard(78);
    bowser_flame_move(FALSE);

    if (bowser_flame_should_despawn(900)) {
        obj_mark_for_deletion(o);
    }

    if (o->oVelY < sFlameFloatingYLimit[o->oBehParams2ndByte]) {
        o->oVelY = sFlameFloatingYLimit[o->oBehParams2ndByte];
    }

    if (o->oMoveFlags & OBJ_MOVE_LANDED) {
        if (o->oBehParams2ndByte == 0) {
            spawn_object(o, MODEL_RED_FLAME, bhvFlameLargeBurningOut);
        } else {
            spawn_object(o, MODEL_NONE, bhvBlueFlamesGroup); //? wonder if they meant MODEL_BLUE_FLAME?
        }
        obj_mark_for_deletion(o);
    }

    o->oGraphYOffset = o->header.gfx.scale[1] * 14.0f;
    bowser_flame_set_hitbox();
}

static void original_bhv_blue_bowser_flame_init(void) {
    o->oInteractionSubtype &= ~INT_SUBTYPE_BOWSER_ATTACK;
    obj_translate_xz_gameplay(o, 80.0f);
    o->oAnimState = (s32) (random_float() * 10.0f);
    o->oVelY = 7.0f;
    o->oForwardVel = 35.0f;
    o->oFlameScale = 3.0f;
    o->oFlameUnusedRand = random_float() * 0.5f;
    o->oGravity = 1.0f;
    o->oFlameSpeedTimerOffset = (s32) (rng_float(RNG_GAMEPLAY) * 64.0f);
}

static void original_bhv_blue_bowser_flame_loop(void) {
    s32 i;

    if (o->oFlameScale < 16.0f) {
        o->oFlameScale = o->oFlameScale + 0.5f;
    }

    cur_obj_scale(o->oFlameScale);
    bowser_flame_set_hitbox();
    cur_obj_update_floor_and_move_standard(78);

    if (o->oTimer > 20) {
        if (o->oBehParams2ndByte == 0) {
            for (i = 0; i < 3; i++) {
                spawn_object_relative_with_scale(0, 0, 0, 0, 5.0f, o, MODEL_RED_FLAME,
                                                 bhvFlameFloatingLanding);
            }
        } else {
            spawn_object_relative_with_scale(1, 0, 0, 0, 8.0f, o, MODEL_BLUE_FLAME,
                                             bhvFlameFloatingLanding);
            spawn_object_relative_with_scale(2, 0, 0, 0, 8.0f, o, MODEL_BLUE_FLAME,
                                             bhvFlameFloatingLanding);
        }
        obj_mark_for_deletion(o);
    }
}

static void original_bhv_flame_bouncing_init(void) {
    o->oInteractionSubtype &= ~INT_SUBTYPE_BOWSER_ATTACK;
    o->oAnimState = (s32) (random_float() * 10.0f);
    o->oVelY = 30.0f;
    o->oForwardVel = 20.0f;
    o->oFlameScale = o->header.gfx.scale[0];
    o->oFlameSpeedTimerOffset = (s32) (rng_float(RNG_GAMEPLAY) * 64.0f);
}

static void original_bhv_flame_bouncing_loop(void) {
    struct Object *bowser;

    if (o->oTimer == 0) {
        o->oFlameBowser = cur_obj_nearest_object_with_behavior(bhvBowser);
    }

    bowser = o->oFlameBowser;
    o->oForwardVel = 15.0f;
    o->oBounciness = -1.0f;
    cur_obj_scale(o->oFlameScale);
    bowser_flame_set_hitbox();
    cur_obj_update_floor_and_move_standard(78);

    if (bowser_flame_should_despawn(300)) {
        obj_mark_for_deletion(o);
    }

    if (bowser != NULL) {
        if (bowser->oHeldState == HELD_FREE) {
            if (lateral_dist_between_objects(o, bowser) < 300.0f) {
                obj_mark_for_deletion(o);
            }
        }
    }
}

static void original_bhv_blue_flames_group_loop(void) {
    struct Object *flame;
    s32 i;

    if (o->oTimer == 0) {
        o->oMoveAngleYaw = obj_angle_to_object(o, gMarioObject);
        o->oBlueFlameNextScale = 5.0f;
    }

    if (o->oTimer < 16) {
        if (!(o->oTimer & 1)) {
            for (i = 0; i < 3; i++) {
                flame = spawn_object(o, MODEL_BLUE_FLAME, bhvFlameBouncing);
                flame->oMoveAngleYaw += i * DEGREES(120);
                flame->header.gfx.scale[0] = o->oBlueFlameNextScale;
            }
            o->oBlueFlameNextScale -= 0.5f;
        }
    } else {
        obj_mark_for_deletion(o);
    }
}
