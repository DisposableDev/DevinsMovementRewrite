// A run contains only the two native flame loops. Neither can change options.
// Always read the live preset outside that run, including after pause or reset.
static s32 sBowserFlameRunPreset = -1;

void bowser_flame_begin_run(void) {
    sBowserFlameRunPreset = game_options_get(GO_BOWSER_FIGHTS);
}

void bowser_flame_end_run(void) {
    sBowserFlameRunPreset = -1;
}

static s32 bowser_flames_use_original_fights(void) {
    if (sBowserFlameRunPreset >= 0) {
        return sBowserFlameRunPreset == 1;
    }
    return game_options_get(GO_BOWSER_FIGHTS) == 1
           && (gCurrLevelNum == LEVEL_BOWSER_1 || gCurrLevelNum == LEVEL_BOWSER_2
               || gCurrLevelNum == LEVEL_BOWSER_3);
}

static s32 original_bowser_flame_should_despawn(s32 maxTime);
static void original_bhv_flame_bowser_init(void);
static void original_bhv_flame_large_burning_out_init(void);
static void original_bhv_flame_bowser_loop(void);
static void original_bhv_flame_moving_forward_growing_init(void);
static void original_bhv_flame_moving_forward_growing_loop(void);
static void original_bhv_flame_floating_landing_init(void);
static void original_bhv_flame_floating_landing_loop(void);
static void original_bhv_blue_bowser_flame_init(void);
static void original_bhv_blue_bowser_flame_loop(void);
static void original_bhv_flame_bouncing_init(void);
static void original_bhv_flame_bouncing_loop(void);
static void original_bhv_blue_flames_group_loop(void);

// bowser_flame.inc.c

static void bowser_flame_set_hitbox(void) {
    static struct ObjectHitbox interaction = {
        .interactType = INTERACT_FLAME,
        .damageOrCoinValue = 1,
    };
    if (!(o->oFlags & OBJ_FLAG_HITBOX_WAS_SET)) {
        obj_set_hitbox(o, &interaction);
    }
    flame_set_sprite_hitbox();
}

static void bowser_flame_despawn_with_preset(s32 original) {
    obj_mark_for_deletion(o);
    try_spawn_particle(o, MODEL_NONE, bhvBlackSmokeUpward, PARTICLE_PRIORITY_AMBIENT);

    s32 dropCoin;
    if (original) {
        dropCoin = rng_bounded(RNG_GAMEPLAY, 10) == 0;
    } else {
        dropCoin = rng_bounded(RNG_GAMEPLAY, 100) < (gCurrLevelNum == LEVEL_BOWSER_3 ? 10 : 5);
    }
    if (dropCoin) {
        spawn_object(o, MODEL_YELLOW_COIN, bhvTemporaryYellowCoin);
    }
}

void bowser_flame_despawn(void) {
    bowser_flame_despawn_with_preset(bowser_flames_use_original_fights());
}

static s32 bowser_blue_flame_lifetime(void) {
    switch (gCurrLevelNum) {
        case LEVEL_BOWSER_1:
            return 105;
        case LEVEL_BOWSER_2:
            return 165;
        case LEVEL_BOWSER_3:
            return o->oBehParams & BOWSER_FLAME_FLOOR_SPIT ? 180 : 225;
        default:
            return BOWSER_FLAME_AIR_TIMEOUT_FRAMES;
    }
}

static s32 current_bowser_flame_should_despawn(s32 maxTime);
s32 bowser_flame_should_despawn(s32 maxTime) {
    if (bowser_flames_use_original_fights()) {
        return original_bowser_flame_should_despawn(maxTime);
    }
    return current_bowser_flame_should_despawn(maxTime);
}

static s32 current_bowser_flame_should_despawn(s32 maxTime) {
    if (o->oBehParams & BOWSER_FLAME_DOUBLE_LIFETIME) {
        maxTime *= 2;
    }
    if (o->oTimer >= maxTime) {
        return TRUE;
    }

    // Flames should despawn if they fall off the arena.
    if ((o->oMoveFlags & OBJ_MOVE_MASK_ON_GROUND) && o->oFloorType == SURFACE_BURNING) {
        return TRUE;
    }
    if ((o->oMoveFlags & OBJ_MOVE_MASK_ON_GROUND) && o->oFloorType == SURFACE_DEATH_PLANE) {
        return TRUE;
    }

    return FALSE;
}

static f32 bowser_red_ground_flame_speed(void) {
    if (gCurrLevelNum == LEVEL_BOWSER_3) {
        return BOWSER_FIGHT_3_RED_GROUND_SPEED;
    }
    return gCurrLevelNum == LEVEL_BOWSER_1 ? 4.0f : 8.5f;
}

static s16 bowser_blue_flame_turn_speed(void) {
    return gCurrLevelNum == LEVEL_BOWSER_3 ? BOWSER_FIGHT_3_BLUE_FLAME_TURN_SPEED
                                           : BOWSER_BLUE_FLAME_TURN_SPEED;
}

static s16 bowser_flame_next_yaw(s16 yaw, s16 turnSpeed) {
    if (gCurrLevelNum == LEVEL_BOWSER_3 && turnSpeed > 0 && turnSpeed < 0x200) {
        f32 dx = gMarioObject->oPosX - o->oPosX;
        f32 dz = gMarioObject->oPosZ - o->oPosZ;
        f32 sine, cosine;
        sincos_bhaskara((u16) yaw, &sine, &cosine);
        f32 cross = cosine * dx - sine * dz;
        // Leave enough margin for the turn increment and both trig approximations.
        // Near the target and the opposite heading, preserve the native wrap/clamp.
        if (absf(cross) > (absf(dx) + absf(dz)) * 0.08f) {
            s16 turn = cross < 0.0f ? -turnSpeed : turnSpeed;
            return (s16) (yaw + turn);
        }
    }
    return approach_s16_symmetric(yaw, obj_angle_to_object(o, gMarioObject), turnSpeed);
}

static void bowser_flame_rotate_yaw_toward_mario(s16 turnSpeed) {
    if (gCurrLevelNum != LEVEL_BOWSER_3) {
        cur_obj_rotate_yaw_toward(obj_angle_to_object(o, gMarioObject), turnSpeed);
        return;
    }
    s16 yaw = (s16) o->oMoveAngleYaw;
    s16 nextYaw = bowser_flame_next_yaw(yaw, turnSpeed);
    o->oMoveAngleYaw = nextYaw;
    o->oAngleVelYaw = (s16) (nextYaw - yaw);
}

void bhv_flame_bowser_init(void) {
    if (bowser_flames_use_original_fights()) {
        original_bhv_flame_bowser_init();
        return;
    }

    o->oAnimState = (s32) (random_float() * 10.0f);
    if (o->oBehParams & BOWSER_FLAME_GROUND_BREATH) {
        // Breath fire keeps its incoming heading and follows the floor immediately.
        o->oAction = 1;
        o->oVelY = 0.0f;
        o->oGravity = 0.0f;
        o->oForwardVel = bowser_red_ground_flame_speed();
        o->oFlameScale = rng_float(RNG_GAMEPLAY) * 2.0f + 6.0f;
        return;
    }
    o->oMoveAngleYaw = rng_u16(RNG_GAMEPLAY);
    o->oVelY = rng_bounded(RNG_GAMEPLAY, 5) == 0 ? 80.0f : 20.0f;
    o->oForwardVel = 10.0f;
    o->oGravity = -0.8f - rng_float(RNG_GAMEPLAY) * 0.4f;
    o->oFlameScale = rng_float(RNG_GAMEPLAY) + 1.0f;
}

void bhv_flame_large_burning_out_init(void) {
    if (bowser_flames_use_original_fights()) {
        original_bhv_flame_large_burning_out_init();
        return;
    }

    o->oAnimState = (s32) (random_float() * 10.0f);
    o->oMoveAngleYaw = rng_u16(RNG_GAMEPLAY);
    o->oGravity = -0.8f - rng_float(RNG_GAMEPLAY) * 0.4f;
    o->oVelY = 10.0f;
    o->oForwardVel = 0.0f;
    o->oFlameScale = 7.0f;
}

static f32 sBowserFlameHeadingSin, sBowserFlameHeadingCos;
static s32 sBowserFlameHeadingValid;

// Only the caller that just updated movement can reuse its fixed-floor heading.
static void bowser_flame_move(s32 useFixedHeading) {
    s32 timer = ((o->oFlameSpeedTimerOffset + gGlobalTimer) & 0x3F) << 10;
    f32 sine, cosine;
    if (useFixedHeading) {
        sine = sBowserFlameHeadingSin;
        cosine = sBowserFlameHeadingCos;
    } else {
        sine = sins(o->oMoveAngleYaw);
        cosine = coss(o->oMoveAngleYaw);
    }
    o->oPosX += sine * sins(timer) * 4.0f;
    o->oPosZ += cosine * sins(timer) * 4.0f;
}

// The 1,200-unit center disk lies wholly inside the static star and outside
// every falling piece, including its walls. Vertical/water updates still run.
static s32 bowser_flame_has_fixed_arena_support(void) {
    return gCurrLevelNum == LEVEL_BOWSER_3 && gCollisionFlags == 0 && o->oAction != 0
           && o->oForwardVel == 0.0f && o->oVelY == 0.0f && o->oGravity == 0.0f && o->oRoom == -1
           && o->oWallHitboxRadius <= 0.1f && o->oFloor != NULL
           && !(o->activeFlags & (ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM))
           && !(o->oMoveFlags & OBJ_MOVE_MASK_IN_WATER) && !(o->oFloor->flags & SURFACE_FLAG_DYNAMIC)
           && o->oFloor->normal.y == 1.0f && o->oFloorType == SURFACE_DEFAULT
           && o->oFloorHeight == 307.0f && o->oPosY == 307.0f
           && sqr(o->oPosX) + sqr(o->oPosZ) < sqr(1200.0f);
}

#include "bowser_flame_edge_clearance.inc.c"

static s32 bowser_flame_has_edge_clearance(f32 x, f32 z, f32 travel) {
    if (gCurrAreaIndex != 1 || !(x >= -2560.0f && x < 2560.0f && z >= -2560.0f && z < 2560.0f)) {
        return FALSE;
    }
    u32 column = ((s32) x + 2560) >> 7;
    u32 row = ((s32) z + 2560) >> 7;
    return travel + 6.0f < gBowserArenaEdgeClearance[row][column] * 8;
}

static s32 bowser_flame_has_fixed_arena_floor(void) {
    return gCurrLevelNum == LEVEL_BOWSER_3 && gCollisionFlags == 0 && o->oRoom == -1
           && o->oWallHitboxRadius <= 0.1f && o->oFloor != NULL
           && !(o->activeFlags & (ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM))
           && !(o->oMoveFlags & OBJ_MOVE_MASK_IN_WATER) && !(o->oFloor->flags & SURFACE_FLAG_DYNAMIC)
           && o->oFloor->normal.y == 1.0f && o->oFloorType == SURFACE_DEFAULT
           && o->oFloorHeight == 307.0f && o->oPosY >= 307.0f
           && (sqr(o->oPosX) + sqr(o->oPosZ) < sqr(1200.0f)
               || bowser_flame_has_edge_clearance(o->oPosX, o->oPosZ, absf(o->oForwardVel) * 2.0f));
}

static void bowser_flame_update_floor(s32 fixed) {
    if (gCurrLevelNum != LEVEL_BOWSER_3 || gCollisionFlags != 0 || o->oWallHitboxRadius > 0.1f
        || (o->activeFlags & (ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM))) {
        cur_obj_update_floor_and_walls();
        return;
    }
    // These flames never react to the steep-floor wall flag. Horizontal movement
    // still performs its native edge and slope checks after velocity/drag.
    o->oMoveFlags &= ~OBJ_MOVE_HIT_WALL;
    if (!fixed) {
        o->oFloor = cur_obj_update_floor_height_and_get_floor();
    }
    o->oFloorType = o->oFloor != NULL ? o->oFloor->type : SURFACE_DEFAULT;
    o->oFloorRoom = o->oFloor != NULL ? o->oFloor->room : 0;
    if (o->oPosY > o->oFloorHeight) {
        o->oMoveFlags |= OBJ_MOVE_IN_AIR;
    }
}

static s32 bowser_flame_move_on_fixed_arena_floor(s32 fixed) {
    if (!fixed && !bowser_flame_has_fixed_arena_floor()) {
        return FALSE;
    }
    sincos_bhaskara(o->oMoveAngleYaw, &sBowserFlameHeadingSin, &sBowserFlameHeadingCos);
    sBowserFlameHeadingValid = TRUE;
    o->oVelX = o->oForwardVel * sBowserFlameHeadingSin;
    o->oVelZ = o->oForwardVel * sBowserFlameHeadingCos;
    cur_obj_apply_drag_xz(o->oDragStrength);
    f32 intendedX = o->oPosX + o->oVelX;
    f32 intendedZ = o->oPosZ + o->oVelZ;
    if (sqr(intendedX) + sqr(intendedZ) >= sqr(1200.0f)
        && !bowser_flame_has_edge_clearance(o->oPosX, o->oPosZ, absf(o->oVelX) + absf(o->oVelZ))) {
        return FALSE;
    }
    // The destination has the same flat support as the starting position.
    // Match move_standard(78): drag, horizontal travel, vertical update and speed.
    o->oMoveFlags &= ~OBJ_MOVE_HIT_EDGE;
    o->oPosX = intendedX;
    o->oPosZ = intendedZ;
    // Environment boxes cannot affect this known static, dry arena region.
    // Keep the ordinary path whenever environment regions are active.
    if (gEnvironmentRegions == NULL) {
        u32 ignoreEnvBoxes = o->activeFlags & ACTIVE_FLAG_IGNORE_ENV_BOXES;
        o->activeFlags |= ACTIVE_FLAG_IGNORE_ENV_BOXES;
        cur_obj_move_y(o->oGravity, o->oBounciness, o->oBuoyancy);
        if (!ignoreEnvBoxes) {
            o->activeFlags &= ~ACTIVE_FLAG_IGNORE_ENV_BOXES;
        }
    } else {
        cur_obj_move_y(o->oGravity, o->oBounciness, o->oBuoyancy);
    }
    if (o->oDragStrength == 0.0f && (o->oVelX == 0.0f || o->oVelZ == 0.0f)) {
        f32 speed = ABS(o->oVelX + o->oVelZ);
        o->oForwardVel = o->oForwardVel < 0.0f ? -speed : speed;
        return TRUE;
    }
    s32 negativeSpeed = o->oForwardVel < 0.0f;
    o->oForwardVel = sqrtf(sqr(o->oVelX) + sqr(o->oVelZ));
    if (negativeSpeed) {
        o->oForwardVel = -o->oForwardVel;
    }
    return TRUE;
}

static void bowser_flame_update_movement(void) {
    sBowserFlameHeadingValid = FALSE;
    if (bowser_flame_has_fixed_arena_support()) {
        o->oVelX = 0.0f;
        o->oVelZ = 0.0f;
        o->oMoveFlags &= ~(OBJ_MOVE_HIT_WALL | OBJ_MOVE_HIT_EDGE);
        cur_obj_move_y(o->oGravity, o->oBounciness, o->oBuoyancy);
        return;
    }
    // The first floor query consumes special flags; its result is reusable only
    // when both queries would have used the ordinary collision rules.
    s32 ordinaryQuery = gCollisionFlags == 0;
    s32 fixed = bowser_flame_has_fixed_arena_floor();
    bowser_flame_update_floor(fixed);

    if (ordinaryQuery && o->oAction != 0 && o->oForwardVel == 0.0f && o->oVelY == 0.0f
        && o->oGravity == 0.0f && o->oRoom == -1 && o->oFloor != NULL
        && o->oFloorHeight >= FLOOR_LOWER_LIMIT_MISC
        && !(o->activeFlags & (ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM))
        && !(o->oMoveFlags & OBJ_MOVE_MASK_IN_WATER)) {
        // Settled fire has no horizontal travel. Keep the fresh support query
        // and native vertical update for floor changes, ground flags and water.
        o->oVelX = 0.0f;
        o->oVelZ = 0.0f;
        o->oMoveFlags &= ~OBJ_MOVE_HIT_EDGE;
        cur_obj_move_y(o->oGravity, o->oBounciness, o->oBuoyancy);
    } else if (!bowser_flame_move_on_fixed_arena_floor(fixed)) {
        cur_obj_move_standard(78);
    }
}

void bhv_flame_bowser_loop(void) {
    if (o->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        return;
    }

    if (bowser_flames_use_original_fights()) {
        original_bhv_flame_bowser_loop();
        return;
    }

    if (o->oAction != 0) {
        o->oForwardVel = bowser_red_ground_flame_speed();
    }
    if (o->oForwardVel > 0.0f) {
        s16 turnSpeed = BOWSER_RED_FLAME_TURN_SPEED;
        if (o->oAction != 0 && gCurrLevelNum == LEVEL_BOWSER_3) {
            turnSpeed = BOWSER_FIGHT_3_RED_GROUND_TURN_SPEED;
        }
        bowser_flame_rotate_yaw_toward_mario(turnSpeed);
    }
    bowser_flame_update_movement();

    // Keep red flames staggered even after they reach their falling-speed limit.
    f32 fallSpeedLimit = o->oGravity * 4.0f;
    if (o->oAction == 0 && o->oVelY < fallSpeedLimit) {
        o->oVelY = fallSpeedLimit;
    }

    if (o->oAction == 0) {
        cur_obj_become_tangible();
        bowser_flame_move(sBowserFlameHeadingValid);
        if (o->oTimer >= BOWSER_FLAME_AIR_TIMEOUT_FRAMES) {
            obj_mark_for_deletion(o);
        }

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

        s32 doubleLifetime = o->oBehParams & BOWSER_FLAME_DOUBLE_LIFETIME;
        s32 shrink;
        if (gCurrLevelNum == LEVEL_BOWSER_3 && o->oFlameScale == 8.0f) {
            // Large red embers settle at exactly 8. These are the first frames past 8 * 10 + 5.
            shrink = o->oTimer >= (doubleLifetime ? 145 : 73);
        } else {
            f32 lifetimeScale = doubleLifetime ? 1.7f : 0.85f;
            shrink = o->oTimer / lifetimeScale > o->oFlameScale * 10 + 5.0f;
        }
        if (shrink) {
            o->oFlameScale -= doubleLifetime ? 0.15f / 1.7f : 0.15f / 0.85f;
            if (o->oFlameScale <= 0) {
                bowser_flame_despawn_with_preset(FALSE);
            }
        }
    }

    // The sprite offset and hitbox dimensions belong to this behavior and
    // depend only on its scale after initialization.
    if (gCurrLevelNum == LEVEL_BOWSER_3 && (o->oFlags & OBJ_FLAG_HITBOX_WAS_SET)
        && o->header.gfx.scale[0] == o->oFlameScale && o->header.gfx.scale[1] == o->oFlameScale
        && o->header.gfx.scale[2] == o->oFlameScale) {
        return;
    }
    cur_obj_scale(o->oFlameScale);
    o->oGraphYOffset = o->header.gfx.scale[1] * 14.0f;
    bowser_flame_set_hitbox();
}

void bhv_flame_moving_forward_growing_init(void) {
    if (bowser_flames_use_original_fights()) {
        original_bhv_flame_moving_forward_growing_init();
        return;
    }

    o->oForwardVel = 27.0f;
    obj_translate_xz_gameplay(o, 80.0f);
    o->oAnimState = (s32) (random_float() * 10.0f);
    o->oFlameScale = 3.0f;
}

void bhv_flame_moving_forward_growing_loop(void) {
    if (o->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        return;
    }

    if (bowser_flames_use_original_fights()) {
        original_bhv_flame_moving_forward_growing_loop();
        return;
    }

    cur_obj_rotate_yaw_toward(obj_angle_to_object(o, gMarioObject), BOWSER_RED_FLAME_TURN_SPEED);
    o->oFlameScale = MIN(o->oFlameScale + 0.5f, 30.0f);
    cur_obj_scale(o->oFlameScale);
    bowser_flame_set_hitbox();

    if (o->oMoveAnglePitch > 0x800) {
        o->oMoveAnglePitch -= 0x200;
    }

    cur_obj_set_pos_via_transform();
    cur_obj_update_floor_height();

    if (o->oTimer >= BOWSER_FLAME_AIR_TIMEOUT_FRAMES) {
        obj_mark_for_deletion(o);
    }

    if (o->oPosY < o->oFloorHeight) {
        o->oPosY = o->oFloorHeight;
        struct Object *flame = spawn_object(o, MODEL_RED_FLAME, bhvFlameBowser);
        flame->oMoveAngleYaw = o->oMoveAngleYaw;
        flame->oBehParams |= BOWSER_FLAME_GROUND_BREATH;
        obj_mark_for_deletion(o);
    }
}

f32 sFlameFloatingYLimit[] = { -8.0f, -6.0f, -3.0f };

void bhv_flame_floating_landing_init(void) {
    if (bowser_flames_use_original_fights()) {
        original_bhv_flame_floating_landing_init();
        return;
    }

    if (gCurrLevelNum == LEVEL_BOWSER_3) {
        // Flight slots are one-based. Zero selects ordinary movement.
        o->oFlameFlightSlot = 0;
    }
    o->oAnimState = (s32) (random_float() * 10.0f);
    o->oMoveAngleYaw = rng_u16(RNG_GAMEPLAY);
    if (o->oBehParams2ndByte != 0) {
        o->oForwardVel = rng_float(RNG_GAMEPLAY) * 4.5f;
    } else {
        o->oForwardVel = rng_float(RNG_GAMEPLAY) * 70.0f;
    }
    o->oVelY = rng_float(RNG_GAMEPLAY) * 20.0f;
    if (o->oBehParams2ndByte == 0) {
        o->oGravity = -0.8f - rng_float(RNG_GAMEPLAY) * 0.4f;
    } else {
        o->oGravity = -1.0f;
    }
    o->oFlameFallSpeedLimit = sFlameFloatingYLimit[o->oBehParams2ndByte];
    if (o->oBehParams2ndByte == 0) {
        o->oFlameFallSpeedLimit *= -o->oGravity;
    }
    // Bucket by object age, so pausing, resetting and recycling slots cannot
    // leave a stale event in a global queue. Check the exact timer in the last bucket.
    u32 lifetime =
        o->oBehParams2ndByte == 0 ? BOWSER_FLAME_AIR_TIMEOUT_FRAMES : bowser_blue_flame_lifetime();
    if (o->oBehParams & BOWSER_FLAME_DOUBLE_LIFETIME) {
        lifetime *= 2;
    }
    o->oFlameExpiryBucket = lifetime >> 5;
    o->oFlameSpeedTimerOffset = rng_float(RNG_GAMEPLAY) * 64.0f;
}

#define BOWSER_RED_FLIGHT_SLOT_COUNT 96

struct BowserRedFlight {
    f32 x, y, z;
    f32 forwardVel, velY, gravity;
    s16 yaw;
    u8 waveOffset;
};

struct BowserRedFlightOwner {
    struct Object *object;
    u32 frame;
};

static struct BowserRedFlight sBowserRedFlights[BOWSER_RED_FLIGHT_SLOT_COUNT];
static struct BowserRedFlightOwner sBowserRedFlightOwners[BOWSER_RED_FLIGHT_SLOT_COUNT];
static u32 sBowserRedFlightCursor;

static s32 bowser_flame_can_use_red_flight(void) {
    // Only the dry, static center is eligible. The terminal velocity leaves a
    // flame starting at 390 above the floor for the whole next movement step.
    return o->activeFlags != ACTIVE_FLAG_DEACTIVATED && gCurrAreaIndex == 1
           && gEnvironmentRegions == NULL && o->oAction == 0 && o->oBehParams2ndByte == 0
           && !o->oInteractStatus && (o->oFlags & OBJ_FLAG_HITBOX_WAS_SET)
           && o->oTimer < BOWSER_FLAME_AIR_TIMEOUT_FRAMES && (u32) o->oFlameSpeedTimerOffset < 64
           && o->oDragStrength == 10.0f && o->oMoveFlags == OBJ_MOVE_IN_AIR && o->oPosY >= 390.0f
           && o->oPosY < 20000.0f && sqr(o->oPosX) + sqr(o->oPosZ) < sqr(1200.0f)
           && bowser_flame_has_fixed_arena_floor() && o->oFloorRoom == o->oFloor->room;
}

static void bowser_flame_save_red_flight(void) {
    if (!bowser_flame_can_use_red_flight()) {
        return;
    }
    u32 slot = (u32) o->oFlameFlightSlot - 1;
    if (slot >= BOWSER_RED_FLIGHT_SLOT_COUNT || sBowserRedFlightOwners[slot].object != o) {
        slot = sBowserRedFlightCursor;
        if (++sBowserRedFlightCursor == BOWSER_RED_FLIGHT_SLOT_COUNT) {
            sBowserRedFlightCursor = 0;
        }
        struct BowserRedFlightOwner *owner = &sBowserRedFlightOwners[slot];
        // Keep live links when more flames are eligible than the cache can hold.
        if (owner->object != NULL && (u32) (gGlobalTimer - owner->frame) <= 1) {
            return;
        }
        owner->object = o;
        o->oFlameFlightSlot = slot + 1;
    }
    sBowserRedFlightOwners[slot].frame = gGlobalTimer;
    sBowserRedFlights[slot] = (struct BowserRedFlight){
        .x = o->oPosX,
        .y = o->oPosY,
        .z = o->oPosZ,
        .forwardVel = o->oForwardVel,
        .velY = o->oVelY,
        .gravity = o->oGravity,
        .yaw = (s16) o->oMoveAngleYaw,
        .waveOffset = o->oFlameSpeedTimerOffset,
    };
}

// Match apply_drag_to_value for the floating flame's scripted drag strength.
static inline f32 bowser_flame_apply_flight_drag(f32 value) {
    if (value != 0.0f) {
        f32 decel = sqr(value) * (10.0f * 0.0001L);
        if (value > 0.0f) {
            value -= decel;
            if (value < 0.001L) {
                value = 0.0f;
            }
        } else {
            value += decel;
            if (value > -0.001L) {
                value = 0.0f;
            }
        }
    }
    return value;
}

static s32 bowser_flame_step_red_flight(void) {
    u32 slot = (u32) o->oFlameFlightSlot - 1;
    if (slot >= BOWSER_RED_FLIGHT_SLOT_COUNT || o->oTimer <= 0) {
        return FALSE;
    }
    struct BowserRedFlightOwner *owner = &sBowserRedFlightOwners[slot];
    if (owner->object != o || (u32) (gGlobalTimer - owner->frame) != 1
        || !bowser_flame_can_use_red_flight()) {
        return FALSE;
    }

    struct BowserRedFlight *flight = &sBowserRedFlights[slot];
    if (flight->x != o->oPosX || flight->y != o->oPosY || flight->z != o->oPosZ
        || flight->forwardVel != o->oForwardVel || flight->velY != o->oVelY
        || flight->gravity != o->oGravity || flight->yaw != o->oMoveAngleYaw
        || flight->waveOffset != o->oFlameSpeedTimerOffset) {
        return FALSE;
    }

    s16 yaw = bowser_flame_next_yaw(flight->yaw, BOWSER_RED_FLAME_TURN_SPEED);
    f32 sine, cosine;
    sincos_bhaskara((u16) yaw, &sine, &cosine);
    f32 velX = bowser_flame_apply_flight_drag(flight->forwardVel * sine);
    f32 velZ = bowser_flame_apply_flight_drag(flight->forwardVel * cosine);
    f32 x = flight->x + velX;
    f32 z = flight->z + velZ;
    if (sqr(x) + sqr(z) >= sqr(1200.0f)) {
        return FALSE;
    }

    f32 velY = flight->velY + (flight->gravity + 0.0f);
    if (velY < -78.0f) {
        velY = -78.0f;
    }
    f32 wave = sins(((flight->waveOffset + gGlobalTimer) & 0x3F) << 10);
    f32 speed = sqrtf(sqr(velX) + sqr(velZ));
    o->oAngleVelYaw = (s16) (yaw - flight->yaw);
    o->oMoveAngleYaw = flight->yaw = yaw;
    o->oPosX = flight->x = x + sine * wave * 4.0f;
    o->oPosY = flight->y = flight->y + velY;
    o->oPosZ = flight->z = z + cosine * wave * 4.0f;
    o->oVelX = velX;
    f32 fallSpeedLimit = o->oFlameFallSpeedLimit;
    o->oVelY = flight->velY = velY < fallSpeedLimit ? fallSpeedLimit : velY;
    o->oVelZ = velZ;
    o->oForwardVel = flight->forwardVel = flight->forwardVel < 0.0f ? -speed : speed;
    o->oIntangibleTimer = 0;
    owner->frame = gGlobalTimer;
    return TRUE;
}

void bhv_flame_floating_landing_loop(void) {
    if (o->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        return;
    }

    if (bowser_flames_use_original_fights()) {
        original_bhv_flame_floating_landing_loop();
        return;
    }

    if (gCurrLevelNum == LEVEL_BOWSER_3 && bowser_flame_step_red_flight()) {
        return;
    }
    s16 turnSpeed =
        o->oBehParams2ndByte == 0 ? BOWSER_RED_FLAME_TURN_SPEED : bowser_blue_flame_turn_speed();
    bowser_flame_rotate_yaw_toward_mario(turnSpeed);
    cur_obj_become_tangible();
    bowser_flame_update_movement();
    bowser_flame_move(sBowserFlameHeadingValid);

    if (((o->oMoveFlags & OBJ_MOVE_MASK_ON_GROUND) || ((u32) o->oTimer >> 5) >= o->oFlameExpiryBucket)
        && current_bowser_flame_should_despawn(o->oBehParams2ndByte == 0
                                                   ? BOWSER_FLAME_AIR_TIMEOUT_FRAMES
                                                   : bowser_blue_flame_lifetime())) {
        obj_mark_for_deletion(o);
    }

    f32 fallSpeedLimit = o->oFlameFallSpeedLimit;
    if (o->oVelY < fallSpeedLimit) {
        o->oVelY = fallSpeedLimit;
    }

    if (o->oMoveFlags & OBJ_MOVE_LANDED) {
        if (o->oBehParams2ndByte == 0) {
            spawn_bowser_ground_flame(o);
        } else {
            spawn_object(o, MODEL_NONE, bhvBlueFlamesGroup); //? wonder if they meant MODEL_BLUE_FLAME?
        }
        obj_mark_for_deletion(o);
    }

    if (!(o->oFlags & OBJ_FLAG_HITBOX_WAS_SET)) {
        o->oGraphYOffset = o->header.gfx.scale[1] * 14.0f;
        bowser_flame_set_hitbox();
    }
    if (gCurrLevelNum == LEVEL_BOWSER_3) {
        bowser_flame_save_red_flight();
    }
}

void bhv_blue_bowser_flame_init(void) {
    if (bowser_flames_use_original_fights()) {
        original_bhv_blue_bowser_flame_init();
        return;
    }

    obj_translate_xz_gameplay(o, 80.0f);
    o->oAnimState = (s32) (random_float() * 10.0f);
    o->oVelY = 7.0f;
    o->oForwardVel = o->oBehParams & BOWSER_FLAME_NO_SPLIT ? BOWSER_SPIT_FLAME_SPEED : 31.5f;
    o->oFlameScale = 3.0f;
    o->oFlameUnusedRand = random_float() * 0.5f;
    o->oGravity = -1.0f;
    o->oFlameSpeedTimerOffset = (s32) (rng_float(RNG_GAMEPLAY) * 64.0f);
}

void bhv_blue_bowser_flame_loop(void) {
    if (o->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        return;
    }

    if (bowser_flames_use_original_fights()) {
        original_bhv_blue_bowser_flame_loop();
        return;
    }

    s16 turnSpeed =
        o->oBehParams2ndByte == 0 ? BOWSER_RED_FLAME_TURN_SPEED : bowser_blue_flame_turn_speed();
    if (o->oBehParams & BOWSER_FLAME_NO_SPLIT) {
        o->oForwardVel = BOWSER_SPIT_FLAME_SPEED;
        if (o->oAction != 0) {
            // The first update after touchdown has action timer zero.
            if (gCurrLevelNum == LEVEL_BOWSER_3) {
                o->oForwardVel = MAX(BOWSER_FIGHT_3_SPIT_GROUND_SPEED,
                                     BOWSER_FIGHT_3_SPIT_LANDING_SPEED
                                         - (o->oTimer + 1) * BOWSER_FIGHT_3_SPIT_DECEL);
                turnSpeed = bowser_blue_flame_turn_speed();
            } else {
                o->oForwardVel = MAX(BOWSER_SPIT_FLAME_GROUND_SPEED,
                                     BOWSER_SPIT_FLAME_LANDING_SPEED - (o->oTimer + 1) * 0.9f);
                turnSpeed = BOWSER_SPIT_FLAME_GROUND_TURN_SPEED;
            }
        }
    }
    bowser_flame_rotate_yaw_toward_mario(turnSpeed);

    if (o->oFlameScale < 16.0f) {
        o->oFlameScale = o->oFlameScale + 0.5f;
    }

    cur_obj_scale(o->oFlameScale);
    bowser_flame_set_hitbox();
    bowser_flame_update_movement();

    if (o->oBehParams & BOWSER_FLAME_NO_SPLIT) {
        if (o->oAction == 0 && (o->oMoveFlags & OBJ_MOVE_LANDED)) {
            // Keep this projectile as the ground hazard instead of spawning children.
            o->oAction = 1;
            o->oForwardVel = gCurrLevelNum == LEVEL_BOWSER_3 ? BOWSER_FIGHT_3_SPIT_LANDING_SPEED
                                                             : BOWSER_SPIT_FLAME_LANDING_SPEED;
            o->oVelY = 0.0f;
            o->oGravity = -1.0f;
            o->oBounciness = 0.0f;
        } else if (o->oTimer >= bowser_blue_flame_lifetime()) {
            obj_mark_for_deletion(o);
            if (rng_bounded(RNG_GAMEPLAY, 100) < (gCurrLevelNum == LEVEL_BOWSER_3 ? 10 : 5)) {
                spawn_object(o, MODEL_YELLOW_COIN, bhvTemporaryYellowCoin);
            }
        }
        return;
    }

    if (o->oTimer > 20) {
        if (o->oBehParams2ndByte == 0) {
            s32 count = gCurrLevelNum == LEVEL_BOWSER_3 ? BOWSER_FIGHT_3_SKY_RED_PER_SHOT : 3;
            spawn_bowser_flame_split(o, count);
        } else {
            spawn_object_relative_with_scale(1, 0, 0, 0, 8.0f, o, MODEL_BLUE_FLAME,
                                             bhvFlameFloatingLanding);
            if (gCurrLevelNum != LEVEL_BOWSER_3) {
                spawn_object_relative_with_scale(2, 0, 0, 0, 8.0f, o, MODEL_BLUE_FLAME,
                                                 bhvFlameFloatingLanding);
            }
        }
        obj_mark_for_deletion(o);
    }
}

void bhv_flame_bouncing_init(void) {
    if (bowser_flames_use_original_fights()) {
        original_bhv_flame_bouncing_init();
        return;
    }

    o->oAnimState = (s32) (random_float() * 10.0f);
    o->oGravity = -1.0f;
    o->oVelY = 30.0f;
    o->oForwardVel = 20.0f;
    o->oFlameScale = o->header.gfx.scale[0];
    o->oFlameSpeedTimerOffset = (s32) (rng_float(RNG_GAMEPLAY) * 64.0f);
}

void bhv_flame_bouncing_loop(void) {
    if (o->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        return;
    }

    if (bowser_flames_use_original_fights()) {
        original_bhv_flame_bouncing_loop();
        return;
    }

    cur_obj_rotate_yaw_toward(obj_angle_to_object(o, gMarioObject), bowser_blue_flame_turn_speed());
    o->oForwardVel = gCurrLevelNum == LEVEL_BOWSER_3 ? BOWSER_FIGHT_3_BOUNCING_FLAME_SPEED : 13.5f;
    o->oBounciness = -1.0f;
    cur_obj_scale(o->oFlameScale);
    bowser_flame_set_hitbox();
    if (o->oDragStrength == 0.0f && bowser_flame_has_fixed_arena_floor()
        && sqr(o->oPosX) + sqr(o->oPosZ) < sqr(1100.0f) && ABS(o->oForwardVel) < 90.0f) {
        // Travel stays inside the fixed disk, including the next position.
        o->oMoveFlags &= ~(OBJ_MOVE_HIT_WALL | OBJ_MOVE_HIT_EDGE);
        cur_obj_compute_vel_xz();
        o->oPosX += o->oVelX;
        o->oPosZ += o->oVelZ;
        cur_obj_move_y(o->oGravity, o->oBounciness, o->oBuoyancy);
        o->oForwardVel = sqrtf(sqr(o->oVelX) + sqr(o->oVelZ));
    } else {
        bowser_flame_update_movement();
    }

    if (current_bowser_flame_should_despawn(bowser_blue_flame_lifetime())) {
        obj_mark_for_deletion(o);
    }
}

void bhv_blue_flames_group_loop(void) {
    if (bowser_flames_use_original_fights()) {
        original_bhv_blue_flames_group_loop();
        return;
    }

    if (o->oTimer == 0) {
        o->oMoveAngleYaw = obj_angle_to_object(o, gMarioObject);
    }

    s32 flameIndex = (o->oTimer / BOWSER_BLUE_GROUP_SPAWN_INTERVAL) * 3;
    s32 flameCount = gCurrLevelNum == LEVEL_BOWSER_3 ? BOWSER_FIGHT_3_BLUE_GROUP_FLAME_COUNT
                                                     : BOWSER_BLUE_GROUP_FLAME_COUNT;
    if (flameIndex >= flameCount) {
        obj_mark_for_deletion(o);
        return;
    }
    if (o->oTimer % BOWSER_BLUE_GROUP_SPAWN_INTERVAL == 0) {
        // Emit each ring together in its three radial directions.
        o->oBlueFlameNextScale = 5.0f - (flameIndex / 3) * 0.5f;
        for (s32 i = 0; i < 3; i++) {
            struct Object *flame = spawn_object(o, MODEL_BLUE_FLAME, bhvFlameBouncing);
            if (flame != NULL) {
                flame->oMoveAngleYaw += i * DEGREES(120);
                flame->header.gfx.scale[0] = o->oBlueFlameNextScale;
            }
        }
    }
}

#include "bowser_flame_original.inc.c"
