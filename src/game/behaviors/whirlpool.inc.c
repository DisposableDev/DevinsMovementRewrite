// Whirlpool visuals/interaction and shared bubble-emitter configuration for whirlpools and jets.

static struct ObjectHitbox sWhirlpoolHitbox = {
    /* interactType:      */ INTERACT_WHIRLPOOL,
    /* downOffset:        */ 0,
    /* damageOrCoinValue: */ 0,
    /* health:            */ 0,
    /* numLootCoins:      */ 0,
    /* radius:            */ 200,
    /* height:            */ 500,
    /* hurtboxRadius:     */ 0,
    /* hurtboxHeight:     */ 0,
};

void bhv_whirlpool_init(void) {
    o->oFaceAnglePitch = 0;
    o->oFaceAngleRoll = 0;
}

void whirlpool_set_hitbox(void) {
    obj_set_hitbox(o, &sWhirlpoolHitbox);
}

void whirlpool_orient_graph(void) {
    f32 cosPitch = coss(o->oFaceAnglePitch);
    f32 sinPitch = sins(o->oFaceAnglePitch);
    f32 cosRoll = coss(o->oFaceAngleRoll);
    f32 sinRoll = sins(o->oFaceAngleRoll);
    f32 normalX = sinRoll * cosPitch;
    f32 normalY = cosPitch * cosRoll;
    f32 normalZ = sinPitch;
    obj_orient_graph(o, normalX, normalY, normalZ);
}

static s32 publish_jet_stream_bubbles(void) {
    s32 inRange = o->oDistanceToMario < 5000.0f;
    gEnvFxBubbleConfig[ENVFX_STATE_PARTICLECOUNT] = inRange ? JETSTREAM_BUBBLE_COUNT : 0;
    if (inRange) {
        gEnvFxBubbleConfig[ENVFX_STATE_SRC_X] = o->oPosX;
        gEnvFxBubbleConfig[ENVFX_STATE_SRC_Y] = o->oPosY;
        gEnvFxBubbleConfig[ENVFX_STATE_SRC_Z] = o->oPosZ;
    }
    return inRange;
}

// Distance gates bubble emission and visuals; hitbox and sound requests continue each update.
void bhv_whirlpool_loop(void) {
    if (publish_jet_stream_bubbles()) {
        o->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
        whirlpool_orient_graph();
        o->oFaceAngleYaw += 8000;
    } else {
        o->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
    }

    cur_obj_play_sound_1(SOUND_ENV_WATER);

    whirlpool_set_hitbox();
}

// Publish the shared jet source/count in range; distant jets clear only the count.
void bhv_jet_stream_loop(void) {
    publish_jet_stream_bubbles();
    cur_obj_play_sound_1(SOUND_ENV_WATER);
}
