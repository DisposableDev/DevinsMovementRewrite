// Eight equally spaced Bhaskara directions, speed 42.5, drag 30.
// Each row holds the initial velocity and the twelve post-drag values.
// Hex floats preserve the original rounding at each step.
const f32 gWdwMistDirs[8][2] = {
    { 0x0p+0f, 0x1p+0f },  { 0x1.6aaa1cp-1f, 0x1.69696ap-1f },
    { 0x1p+0f, -0x0p+0f }, { 0x1.6aaa1cp-1f, -0x1.69696ap-1f },
    { 0x0p+0f, -0x1p+0f }, { -0x1.6aaa1cp-1f, -0x1.69696ap-1f },
    { -0x1p+0f, 0x0p+0f }, { -0x1.6aaa1cp-1f, 0x1.69696ap-1f },
};
const f32 gWdwMistVel[8][13][2] = {
    {
        { 0x0p+0f, 0x1.54p+5f },
        { 0x0p+0f, 0x1.28a666p+5f },
        { 0x0p+0f, 0x1.07a648p+5f },
        { 0x0p+0f, 0x1.db2a7p+4f },
        { 0x0p+0f, 0x1.b0d4ep+4f },
        { 0x0p+0f, 0x1.8db468p+4f },
        { 0x0p+0f, 0x1.700c4cp+4f },
        { 0x0p+0f, 0x1.56a64p+4f },
        { 0x0p+0f, 0x1.40a2a2p+4f },
        { 0x0p+0f, 0x1.2d5be6p+4f },
        { 0x0p+0f, 0x1.1c54acp+4f },
        { 0x0p+0f, 0x1.0d2c2ap+4f },
        { 0x0p+0f, 0x1.ff2cc2p+3f },
    },
    {
        { 0x1.e1a9eep+4f, 0x1.ep+4f },
        { 0x1.b629eep+4f, 0x1.b4ccccp+4f },
        { 0x1.922a88p+4f, 0x1.9106acp+4f },
        { 0x1.73d72p+4f, 0x1.72df38p+4f },
        { 0x1.59ea64p+4f, 0x1.591502p+4f },
        { 0x1.437ad4p+4f, 0x1.42c116p+4f },
        { 0x1.2fdc26p+4f, 0x1.2f38eap+4f },
        { 0x1.1e8c44p+4f, 0x1.1dfb9cp+4f },
        { 0x1.0f27p+4f, 0x1.0ea5ep+4f },
        { 0x1.015ddep+4f, 0x1.00e9dcp+4f },
        { 0x1.e9e4ecp+3f, 0x1.e91348p+3f },
        { 0x1.d36502p+3f, 0x1.d2a69cp+3f },
        { 0x1.beea06p+3f, 0x1.be3c4cp+3f },
    },
    {
        { 0x1.54p+5f, -0x0p+0f },
        { 0x1.28a666p+5f, -0x0p+0f },
        { 0x1.07a648p+5f, -0x0p+0f },
        { 0x1.db2a7p+4f, -0x0p+0f },
        { 0x1.b0d4ep+4f, -0x0p+0f },
        { 0x1.8db468p+4f, -0x0p+0f },
        { 0x1.700c4cp+4f, -0x0p+0f },
        { 0x1.56a64p+4f, -0x0p+0f },
        { 0x1.40a2a2p+4f, -0x0p+0f },
        { 0x1.2d5be6p+4f, -0x0p+0f },
        { 0x1.1c54acp+4f, -0x0p+0f },
        { 0x1.0d2c2ap+4f, -0x0p+0f },
        { 0x1.ff2cc2p+3f, -0x0p+0f },
    },
    {
        { 0x1.e1a9eep+4f, -0x1.ep+4f },
        { 0x1.b629eep+4f, -0x1.b4ccccp+4f },
        { 0x1.922a88p+4f, -0x1.9106acp+4f },
        { 0x1.73d72p+4f, -0x1.72df38p+4f },
        { 0x1.59ea64p+4f, -0x1.591502p+4f },
        { 0x1.437ad4p+4f, -0x1.42c116p+4f },
        { 0x1.2fdc26p+4f, -0x1.2f38eap+4f },
        { 0x1.1e8c44p+4f, -0x1.1dfb9cp+4f },
        { 0x1.0f27p+4f, -0x1.0ea5ep+4f },
        { 0x1.015ddep+4f, -0x1.00e9dcp+4f },
        { 0x1.e9e4ecp+3f, -0x1.e91348p+3f },
        { 0x1.d36502p+3f, -0x1.d2a69cp+3f },
        { 0x1.beea06p+3f, -0x1.be3c4cp+3f },
    },
    {
        { 0x0p+0f, -0x1.54p+5f },
        { 0x0p+0f, -0x1.28a666p+5f },
        { 0x0p+0f, -0x1.07a648p+5f },
        { 0x0p+0f, -0x1.db2a7p+4f },
        { 0x0p+0f, -0x1.b0d4ep+4f },
        { 0x0p+0f, -0x1.8db468p+4f },
        { 0x0p+0f, -0x1.700c4cp+4f },
        { 0x0p+0f, -0x1.56a64p+4f },
        { 0x0p+0f, -0x1.40a2a2p+4f },
        { 0x0p+0f, -0x1.2d5be6p+4f },
        { 0x0p+0f, -0x1.1c54acp+4f },
        { 0x0p+0f, -0x1.0d2c2ap+4f },
        { 0x0p+0f, -0x1.ff2cc2p+3f },
    },
    {
        { -0x1.e1a9eep+4f, -0x1.ep+4f },
        { -0x1.b629eep+4f, -0x1.b4ccccp+4f },
        { -0x1.922a88p+4f, -0x1.9106acp+4f },
        { -0x1.73d72p+4f, -0x1.72df38p+4f },
        { -0x1.59ea64p+4f, -0x1.591502p+4f },
        { -0x1.437ad4p+4f, -0x1.42c116p+4f },
        { -0x1.2fdc26p+4f, -0x1.2f38eap+4f },
        { -0x1.1e8c44p+4f, -0x1.1dfb9cp+4f },
        { -0x1.0f27p+4f, -0x1.0ea5ep+4f },
        { -0x1.015ddep+4f, -0x1.00e9dcp+4f },
        { -0x1.e9e4ecp+3f, -0x1.e91348p+3f },
        { -0x1.d36502p+3f, -0x1.d2a69cp+3f },
        { -0x1.beea06p+3f, -0x1.be3c4cp+3f },
    },
    {
        { -0x1.54p+5f, 0x0p+0f },
        { -0x1.28a666p+5f, 0x0p+0f },
        { -0x1.07a648p+5f, 0x0p+0f },
        { -0x1.db2a7p+4f, 0x0p+0f },
        { -0x1.b0d4ep+4f, 0x0p+0f },
        { -0x1.8db468p+4f, 0x0p+0f },
        { -0x1.700c4cp+4f, 0x0p+0f },
        { -0x1.56a64p+4f, 0x0p+0f },
        { -0x1.40a2a2p+4f, 0x0p+0f },
        { -0x1.2d5be6p+4f, 0x0p+0f },
        { -0x1.1c54acp+4f, 0x0p+0f },
        { -0x1.0d2c2ap+4f, 0x0p+0f },
        { -0x1.ff2cc2p+3f, 0x0p+0f },
    },
    {
        { -0x1.e1a9eep+4f, 0x1.ep+4f },
        { -0x1.b629eep+4f, 0x1.b4ccccp+4f },
        { -0x1.922a88p+4f, 0x1.9106acp+4f },
        { -0x1.73d72p+4f, 0x1.72df38p+4f },
        { -0x1.59ea64p+4f, 0x1.591502p+4f },
        { -0x1.437ad4p+4f, 0x1.42c116p+4f },
        { -0x1.2fdc26p+4f, 0x1.2f38eap+4f },
        { -0x1.1e8c44p+4f, 0x1.1dfb9cp+4f },
        { -0x1.0f27p+4f, 0x1.0ea5ep+4f },
        { -0x1.015ddep+4f, 0x1.00e9dcp+4f },
        { -0x1.e9e4ecp+3f, 0x1.e91348p+3f },
        { -0x1.d36502p+3f, 0x1.d2a69cp+3f },
        { -0x1.beea06p+3f, 0x1.be3c4cp+3f },
    },
};
const f32 gWdwMistFade[12] = {
    0x1.d5ab56p-1f, 0x1.ab56aep-1f, 0x1.810204p-1f, 0x1.56ad5ap-1f, 0x1.2c58b2p-1f, 0x1.020408p-1f,
    0x1.af5ebep-2f, 0x1.5ab56ap-2f, 0x1.060c18p-2f, 0x1.62c58cp-3f, 0x1.72e5ccp-4f, 0x1.020408p-7f,
};
_Static_assert(ARRAY_COUNT(gWdwMistVel[0]) == ARRAY_COUNT(gWdwMistFade) + 1,
               "Each mist frame needs its current and next velocity");

// Eight-puff WDW path. Preserve the iterative world-coordinate additions.
static void wdw_mist_loop(void) {
    s32 age = o->oTimer;
    s32 dir = o->oWdwMistIndex - 1;
    if ((u32) age >= ARRAY_COUNT(gWdwMistFade)) {
        obj_mark_for_deletion(o);
        return;
    }
    if (age == 0) {
        o->oWhitePuffScaleX = o->header.gfx.scale[0];
        o->oWhitePuffOpacityDiff = -21;
        o->oWhitePuffGrowWhileFading = 0;
    }
    o->oVelX = gWdwMistVel[dir][age][0];
    o->oVelZ = gWdwMistVel[dir][age][1];
    o->oVelY = 36.0f - 4.0f * age;
    vec3f_add(&o->oPosVec, &o->oVelVec);
    o->oVelX = gWdwMistVel[dir][age + 1][0];
    o->oVelZ = gWdwMistVel[dir][age + 1][1];
    o->oOpacity = 254 - 21 * (age + 1);
    cur_obj_scale(o->oWhitePuffScaleX * gWdwMistFade[age]);
}

void bhv_white_puff_exploding_loop(void) {
    if (o->oWdwMistIndex > 0 && o->oWdwMistIndex <= ARRAY_COUNT(gWdwMistVel)) {
        wdw_mist_loop();
        return;
    }
    f32 stepStartY = o->oPosY;

    if (o->oTimer == 0) {
        f32 sine, cosine;
        sincos_bhaskara((u16) o->oMoveAngleYaw, &sine, &cosine);
        o->oVelX = o->oForwardVel * sine;
        o->oVelZ = o->oForwardVel * cosine;
        o->oWhitePuffScaleX = o->header.gfx.scale[0];
        switch (o->oBehParams2ndByte) {
            case WHITE_PUFF_EXPLODE_BP_FAST_FADE:
                o->oOpacity = 254;
                o->oWhitePuffOpacityDiff = -21;
                o->oWhitePuffGrowWhileFading = 0;
                break;
            case WHITE_PUFF_EXPLODE_BP_VANISH_RING:
            case WHITE_PUFF_EXPLODE_BP_WATER_DOWN_IMPULSE:
                o->oOpacity = 254;
                o->oWhitePuffOpacityDiff =
                    o->oBehParams2ndByte == WHITE_PUFF_EXPLODE_BP_WATER_DOWN_IMPULSE ? -14 : -10;
                o->oWhitePuffGrowWhileFading = 1;
                break;
            case WHITE_PUFF_EXPLODE_BP_SLOW_FADE:
                o->oOpacity = 254;
                o->oWhitePuffOpacityDiff = -13;
                o->oWhitePuffGrowWhileFading = 1;
                break;
            case WHITE_PUFF_EXPLODE_BP_GROUND_POUND_IMPACT:
                o->oOpacity = 254;
                o->oWhitePuffOpacityDiff = -16;
                o->oWhitePuffGrowWhileFading = 1;
                break;
        }
    }

    if ((o->oBehParams2ndByte == WHITE_PUFF_EXPLODE_BP_GROUND_POUND_IMPACT && o->oTimer >= 15)
        || (o->oBehParams2ndByte == WHITE_PUFF_EXPLODE_BP_WATER_DOWN_IMPULSE && o->oTimer >= 18)) {
        obj_mark_for_deletion(o);
        return;
    }

    cur_obj_move_using_vel_and_gravity();
    cur_obj_apply_drag_xz(o->oDragStrength);

    if (o->oBehParams2ndByte == WHITE_PUFF_EXPLODE_BP_WATER_DOWN_IMPULSE) {
        struct Surface *floor;
        // Query from pre-step height so a falling puff can detect the floor it crossed.
        f32 floorHeight = find_floor(o->oPosX, stepStartY, o->oPosZ, &floor);
        if (floor != NULL && o->oPosY <= floorHeight) {
            obj_mark_for_deletion(o);
            return;
        }
    }

    if (o->oVelY > 100.0f) {
        o->oVelY = 100.0f;
    }

    if (o->oTimer > (o->oBehParams2ndByte == WHITE_PUFF_EXPLODE_BP_VANISH_RING ? 26 : 20)) {
        obj_mark_for_deletion(o);
    }

    if (o->oOpacity) {
        f32 scale;
        o->oOpacity += o->oWhitePuffOpacityDiff;
        if (o->oOpacity < 2) {
            obj_mark_for_deletion(o);
        }
        if (o->oWhitePuffGrowWhileFading) {
            scale = o->oWhitePuffScaleX * ((254 - o->oOpacity) / 254.0f);
        } else {
            scale = o->oWhitePuffScaleX * (o->oOpacity / 254.0f);
        }
        cur_obj_scale(scale);
    }
}
