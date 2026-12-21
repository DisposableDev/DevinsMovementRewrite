// exclamation_box.inc.c

struct ObjectHitbox sExclamationBoxHitbox = {
    .interactType = INTERACT_BREAKABLE,
    .downOffset = 5,
    .damageOrCoinValue = 0,
    .health = 1,
    .numLootCoins = 0,
    .radius = 40,
    .height = 30,
    .hurtboxRadius = 40,
    .hurtboxHeight = 30,
};

struct ExclamationBoxContents {
    ModelID32 model;
    const BehaviorScript *behavior;
    u8 behParam;
};

struct ExclamationBoxContents sExclamationBoxContents[] = {
    [EXCLAMATION_BOX_BP_WING_CAP] = { MODEL_MARIOS_WING_CAP, bhvWingCap, 0 },
    [EXCLAMATION_BOX_BP_METAL_CAP] = { MODEL_MARIOS_METAL_CAP, bhvMetalCap, 0 },
    [EXCLAMATION_BOX_BP_VANISH_CAP] = { MODEL_MARIOS_CAP, bhvVanishCap, 0 },
    [EXCLAMATION_BOX_BP_KOOPA_SHELL] = { MODEL_KOOPA_SHELL, bhvKoopaShell, 0 },
    [EXCLAMATION_BOX_BP_COINS_1] = { MODEL_YELLOW_COIN, bhvSingleCoinGetsSpawned, 0 },
    [EXCLAMATION_BOX_BP_COINS_3] = { MODEL_NONE, bhvThreeCoinsSpawn, 0 },
    [EXCLAMATION_BOX_BP_COINS_10] = { MODEL_NONE, bhvTenCoinsSpawn, 0 },
    [EXCLAMATION_BOX_BP_1UP_WALKING] = { MODEL_1UP, bhv1upWalking, 0 },
    [EXCLAMATION_BOX_BP_STAR_1] = { MODEL_STAR, bhvSpawnedStar, 0 },
    [EXCLAMATION_BOX_BP_1UP_RUNNING_AWAY] = { MODEL_1UP, bhv1upRunningAway, 0 },
    [EXCLAMATION_BOX_BP_STAR_2] = { MODEL_STAR, bhvSpawnedStar, 1 },
    [EXCLAMATION_BOX_BP_STAR_3] = { MODEL_STAR, bhvSpawnedStar, 2 },
    [EXCLAMATION_BOX_BP_STAR_4] = { MODEL_STAR, bhvSpawnedStar, 3 },
    [EXCLAMATION_BOX_BP_STAR_5] = { MODEL_STAR, bhvSpawnedStar, 4 },
    [EXCLAMATION_BOX_BP_STAR_6] = { MODEL_STAR, bhvSpawnedStar, 5 },
};

void bhv_rotating_exclamation_mark_loop(void) {
    if (o->parentObj->oAction != EXCLAMATION_BOX_ACT_OUTLINE) {
        obj_mark_for_deletion(o);
    }
}

static s32 exclamation_box_cap_is_unlocked(void) {
#ifdef UNLOCK_ALL
    return TRUE;
#else
    return (save_file_get_flags() & sCapSaveFlags[o->oBehParams2ndByte])
           || GET_BPARAM1(o->oBehParams) != EXCLAMATION_BOX_BP1_NEEDS_SWITCH
           || (gCurrLevelNum == LEVEL_CASTLE_GROUNDS && gCurrAreaIndex == 1
               && o->oBehParams2ndByte == EXCLAMATION_BOX_BP_WING_CAP
               && save_file_has_castle_wing_cap(gCurrSaveFileNum - 1));
#endif
}

void exclamation_box_act_init(void) {
    if (o->oBehParams2ndByte < EXCLAMATION_BOX_BP_KOOPA_SHELL) {
        o->oAnimState = o->oBehParams2ndByte;
        const u8 tangible = exclamation_box_cap_is_unlocked();
        o->oAction = tangible ? EXCLAMATION_BOX_ACT_ACTIVE : EXCLAMATION_BOX_ACT_OUTLINE;
    } else {
        o->oAnimState = EXCLAMATION_BOX_ANIM_STATE_YELLOW;
        o->oAction = EXCLAMATION_BOX_ACT_ACTIVE;
    }
}

void exclamation_box_act_outline(void) {
    cur_obj_become_intangible();
    if (o->oTimer == 0) {
        spawn_object(o, MODEL_EXCLAMATION_POINT, bhvRotatingExclamationMark);
        cur_obj_set_model(MODEL_EXCLAMATION_BOX_OUTLINE);
    }
    if (exclamation_box_cap_is_unlocked()) {
        o->oAction = EXCLAMATION_BOX_ACT_ACTIVE;
        cur_obj_set_model(MODEL_EXCLAMATION_BOX);
    }
}

void exclamation_box_act_active(void) {
    obj_set_hitbox(o, &sExclamationBoxHitbox);
    if (o->oTimer == 0) {
        cur_obj_unhide();
        cur_obj_become_tangible();
        o->oInteractStatus = INT_STATUS_NONE;
        o->oPosY = o->oHomeY;
        o->oGraphYOffset = 0.0f;
    }
    if (cur_obj_was_attacked_or_ground_pounded()) {
        player_stats_add(PS_EXCLAMATION_BLOCKS_BROKEN, 1);
        cur_obj_become_intangible();
        o->oExclamationBoxScaleAngle = 0x4000;
        o->oVelY = 30.0f;
        o->oGravity = -8.0f;
        o->oAction = EXCLAMATION_BOX_ACT_SCALING;
        queue_rumble_data(5, 80);
    }
    load_object_collision_model();
}

void exclamation_box_act_scaling(void) {
    cur_obj_move_using_fvel_and_gravity();
    if (o->oVelY < 0.0f) {
        o->oVelY = 0.0f;
        o->oGravity = 0.0f;
    }
    o->oGraphYOffset = ((-sins(o->oExclamationBoxScaleAngle) + 1.0f) * 26.0f);
    o->oExclamationBoxHorizontalScale = ((-sins(o->oExclamationBoxScaleAngle) + 1.0f) * 0.5f) + 1.0f;
    o->oExclamationBoxVerticalScale = ((sins(o->oExclamationBoxScaleAngle) + 1.0f) * 0.3f) + 0.0f;
    o->oExclamationBoxScaleAngle += 0x1000;
    obj_scale_xyz(o, (o->oExclamationBoxHorizontalScale * 2.0f),
                  (o->oExclamationBoxVerticalScale * 2.0f), (o->oExclamationBoxHorizontalScale * 2.0f));
    if (o->oTimer == 7) {
        o->oAction = EXCLAMATION_BOX_ACT_EXPLODE;
    }
}

void exclamation_box_spawn_contents(struct ExclamationBoxContents *contentsList, u8 boxType) {
    struct Object *contentsObj = NULL;

    if (boxType < ARRAY_COUNT(sExclamationBoxContents)) {
        struct ExclamationBoxContents *contents = &contentsList[boxType];

        if (contents->behavior == bhvSingleCoinGetsSpawned) {
            obj_spawn_coin_ring(o, 1, 0.0f);
            return;
        }

        contentsObj = spawn_object(o, contents->model, contents->behavior);
        contentsObj->oVelY = 20.0f;
        contentsObj->oForwardVel = 3.0f;
        contentsObj->oMoveAngleYaw = gMarioObject->oMoveAngleYaw;
        OR_BPARAM1(o->oBehParams, contents->behParam);
        if (contents->model == MODEL_STAR) {
            o->oFlags |= OBJ_FLAG_PERSISTENT_RESPAWN;
        }
    }
}

// Place puffs on a horizontal ring and give them equal outward speed.
static void exclamation_box_spawn_mist_ring(s32 requested) {
    s32 count = particle_budget_burst_count(PARTICLE_PRIORITY_MIST, requested);
    for (s32 i = 0; i < count; i++) {
        f32 scale = random_float() * 0.23f + 4.6f;
        struct Object *puff =
            try_spawn_particle(o, MODEL_MIST, bhvWhitePuffExplosion, PARTICLE_PRIORITY_MIST);
        if (puff == NULL) {
            break;
        }

        // Match the native mist emitter's RNG calls per successful allocation.
        (void) random_u16();
        (void) random_float();
        (void) random_float();
        u16 yaw = i * 0x10000 / count;
        f32 sine, cosine;
        if (count == 8) {
            sine = gWdwMistDirs[i][0];
            cosine = gWdwMistDirs[i][1];
            puff->oWdwMistIndex = i + 1;
        } else {
            sincos_bhaskara(yaw, &sine, &cosine);
        }
        puff->oPosX += 90.0f * sine;
        puff->oPosZ += 90.0f * cosine;
        puff->oMoveAngleYaw = yaw;
        puff->oBehParams2ndByte = WHITE_PUFF_EXPLODE_BP_FAST_FADE;
        puff->oGravity = sVariableMistParticles.gravity;
        puff->oDragStrength = 30.0f;
        puff->oForwardVel = 42.5f;
        puff->oVelY = 40.0f;
        obj_scale(puff, scale);
    }
}

void exclamation_box_act_explode(void) {
    s32 smallBurst = gCurrLevelNum == LEVEL_WDW && o->oBehParams2ndByte == EXCLAMATION_BOX_BP_COINS_10;
    exclamation_box_spawn_contents(sExclamationBoxContents, o->oBehParams2ndByte);
    if (smallBurst) {
        if (!compact_spawn_box_burst(o)) {
            exclamation_box_spawn_mist_ring(8);
            spawn_box_star_burst(8, o->oAnimState);
        }
    } else {
        spawn_mist_particles_variable(20, 0, 46.0f);
        spawn_box_star_burst(20, o->oAnimState);
    }
    create_sound_spawner(SOUND_GENERAL_BREAK_BOX);
    if (o->oBehParams2ndByte <= EXCLAMATION_BOX_BP_KOOPA_SHELL) {
        // Cap boxes + Koopa shell boxes.
        o->oAction = EXCLAMATION_BOX_ACT_WAIT_FOR_RESPAWN;
        cur_obj_hide();
    } else {
        obj_mark_for_deletion(o);
    }
}

void exclamation_box_act_wait_for_respawn(void) {
    if (o->oTimer > 300) {
        o->oAction = EXCLAMATION_BOX_ACT_ACTIVE;
    }
}

ObjActionFunc sExclamationBoxActions[] = {
    exclamation_box_act_init,    exclamation_box_act_outline, exclamation_box_act_active,
    exclamation_box_act_scaling, exclamation_box_act_explode, exclamation_box_act_wait_for_respawn,
};

void bhv_exclamation_box_loop(void) {
    if (physics_lab_skip_box_update(o)) {
        return;
    }
    cur_obj_scale(2.0f);
    cur_obj_call_action_function(sExclamationBoxActions);
}
