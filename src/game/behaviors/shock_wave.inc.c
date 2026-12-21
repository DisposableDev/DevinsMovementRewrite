// shock_wave.inc.c

/**
 * Shockwave scale distance hit points
 */

/**
 * Bowser's shockwave attack main loop
 */
void bhv_bowser_shock_wave_loop(void) {
    s16 fadeFrames = 70;
    s32 waveTimer = o->oTimer;
    // Both presets use the wave plane, with tolerance for floor-query rounding.
    f32 footOffset = gMarioState->pos[1] - o->oPosY;
    s32 feetOnWavePlane = footOffset >= -0.01f && footOffset <= 0.01f;
    o->oAnimState = game_options_get(GO_BOWSER_FIGHTS) == 1;
    if (o->oAnimState) {
        o->oBowserShockWaveScale = waveTimer * 10.0f;
        cur_obj_scale(o->oBowserShockWaveScale);
        if (gGlobalTimer % 3 != 0) {
            o->oOpacity--;
        }
        if (waveTimer > fadeFrames) {
            o->oOpacity -= 5;
        }
        if (o->oOpacity <= 0) {
            obj_mark_for_deletion(o);
        }
        if (waveTimer < fadeFrames && feetOnWavePlane && !mario_is_in_air_action()) {
            f32 scale = o->oBowserShockWaveScale;
            f32 dx = gMarioState->pos[0] - o->oPosX;
            f32 dz = gMarioState->pos[2] - o->oPosZ;
            f32 distanceSquared = dx * dx + dz * dz;
            f32 scaleSquared = scale * scale;
            if ((scaleSquared * (1.9f * 1.9f) < distanceSquared
                 && distanceSquared < scaleSquared * (2.4f * 2.4f))
                || (scaleSquared * 16.0f < distanceSquared
                    && distanceSquared < scaleSquared * (4.8f * 4.8f))) {
                gMarioObject->oInteractStatus |= INT_STATUS_MARIO_SHOCKWAVE;
            }
        }
        return;
    }
    if (o->oBehParams2ndByte == BOWSER_SHOCKWAVE_DELAYED
        || o->oBehParams2ndByte == BOWSER_SHOCKWAVE_HEAVY
        || o->oBehParams2ndByte == BOWSER_SHOCKWAVE_LIGHT) {
        waveTimer -= o->oBehParams2ndByte == BOWSER_SHOCKWAVE_DELAYED ? BOWSER_SHOCKWAVE_DELAY_FRAMES
                                                                      : o->oBowserTimer;
        if (waveTimer < 0) {
            o->oOpacity = 0;
            return;
        }
        if (waveTimer == 0) {
            o->oOpacity = 255;
        }
    }

    s32 heavy = o->oBehParams2ndByte == BOWSER_SHOCKWAVE_HEAVY
                || o->oBehParams2ndByte == BOWSER_SHOCKWAVE_DELAYED;
    f32 innerRadius = BOWSER_SHOCKWAVE_INNER_RADIUS;
    if (gCurrLevelNum == LEVEL_BOWSER_3) {
        if (heavy) {
            innerRadius = BOWSER_SHOCKWAVE_BITS_HEAVY_INNER_RADIUS;
        } else {
            innerRadius = BOWSER_SHOCKWAVE_BITS_LIGHT_INNER_RADIUS;
            fadeFrames = BOWSER_SHOCKWAVE_BITS_LIGHT_FRAMES;
        }
    }

    // Scale shockwave as the timer goes on
    o->oBowserShockWaveScale =
        waveTimer * (BOWSER_SHOCKWAVE_MAX_RADIUS / ((fadeFrames - 1) * BOWSER_SHOCKWAVE_OUTER_RADIUS));
    // Keep damage in logical units; the Current mesh has sub-unit precision.
    cur_obj_scale(o->oBowserShockWaveScale / BOWSER_SHOCKWAVE_MESH_SCALE);

    // Slightly reduce opacity each 3 frames
    if (gGlobalTimer % 3 != 0) {
        o->oOpacity--;
    }
    // Reduce opacity faster after 70 frames have passed
    if (waveTimer > fadeFrames) {
        o->oOpacity -= 5;
    }
    // Delete object when it's fully transparent
    if (o->oOpacity <= 0) {
        obj_mark_for_deletion(o);
    }
    if (waveTimer < fadeFrames && feetOnWavePlane && !mario_is_in_air_action()) {
        // Narrow the damaging band by 5%, centered inside the visible ring.
        f32 inset = (BOWSER_SHOCKWAVE_OUTER_RADIUS - innerRadius) * 0.025f;
        f32 inner = o->oBowserShockWaveScale * (innerRadius + inset);
        f32 outer = o->oBowserShockWaveScale * (BOWSER_SHOCKWAVE_OUTER_RADIUS - inset);
        f32 dx = gMarioState->pos[0] - o->oPosX;
        f32 dz = gMarioState->pos[2] - o->oPosZ;
        f32 distanceSquared = dx * dx + dz * dz;
        if (inner * inner < distanceSquared && distanceSquared < outer * outer) {
            mario_queue_bowser_impact_with_strength(o, heavy);
        }
    }
}
