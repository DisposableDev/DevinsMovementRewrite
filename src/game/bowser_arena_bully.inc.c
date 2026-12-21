#define ARENA_BULLY_FEET_DEPTH 3500.0f

// Depth-first animation order of the private Small Bully model.
enum ArenaBullyJoint {
    ARENA_BULLY_ROOT,
    ARENA_BULLY_PELVIS,
    ARENA_BULLY_FIRST_HIP,
    ARENA_BULLY_FIRST_KNEE,
    ARENA_BULLY_FIRST_ANKLE,
    ARENA_BULLY_FIRST_FOOT,
    ARENA_BULLY_SECOND_HIP,
    ARENA_BULLY_SECOND_KNEE,
    ARENA_BULLY_SECOND_ANKLE,
    ARENA_BULLY_SECOND_FOOT,
    ARENA_BULLY_BODY,
    ARENA_BULLY_EYES,
    ARENA_BULLY_HORN,
    ARENA_BULLY_JOINT_COUNT,
};

// The two legs are traversed in order and reuse the same three matrix slots.
enum ArenaBullyMatrix {
    ARENA_BULLY_SCALE_MATRIX,
    ARENA_BULLY_ROOT_MATRIX,
    ARENA_BULLY_PELVIS_MATRIX,
    ARENA_BULLY_HIP_MATRIX,
    ARENA_BULLY_KNEE_MATRIX,
    ARENA_BULLY_ANKLE_MATRIX,
    ARENA_BULLY_BILLBOARD_MATRIX = ARENA_BULLY_HIP_MATRIX,
};

static const struct ArenaBullyMatrixLink {
    u8 parent;
    u8 matrix;
} sArenaBullyMatrixLinks[ARENA_BULLY_JOINT_COUNT] = {
    [ARENA_BULLY_ROOT] = { ARENA_BULLY_SCALE_MATRIX, ARENA_BULLY_ROOT_MATRIX },
    [ARENA_BULLY_PELVIS] = { ARENA_BULLY_ROOT_MATRIX, ARENA_BULLY_PELVIS_MATRIX },
    [ARENA_BULLY_FIRST_HIP] = { ARENA_BULLY_PELVIS_MATRIX, ARENA_BULLY_HIP_MATRIX },
    [ARENA_BULLY_FIRST_KNEE] = { ARENA_BULLY_HIP_MATRIX, ARENA_BULLY_KNEE_MATRIX },
    [ARENA_BULLY_FIRST_ANKLE] = { ARENA_BULLY_KNEE_MATRIX, ARENA_BULLY_ANKLE_MATRIX },
    [ARENA_BULLY_SECOND_HIP] = { ARENA_BULLY_PELVIS_MATRIX, ARENA_BULLY_HIP_MATRIX },
    [ARENA_BULLY_SECOND_KNEE] = { ARENA_BULLY_HIP_MATRIX, ARENA_BULLY_KNEE_MATRIX },
    [ARENA_BULLY_SECOND_ANKLE] = { ARENA_BULLY_KNEE_MATRIX, ARENA_BULLY_ANKLE_MATRIX },
};

static inline s16 geo_arena_bully_angle(s32 joint, s32 axis, s32 frame) {
    // Include the root translation channels. The validated clips store the
    // sampled axes as either a singleton or a channel covering the full clip.
    s32 channel = (joint + 1) * RIG_ROTATION_ATTRIBUTES + 2 * axis;
    return gCurrAnimData[gCurrAnimAttribute[channel + 1] + frame];
}

static inline void geo_arena_bully_transform(Mat4 dest, Mat4 src, Vec3f translation, Vec3s rotation) {
    if ((rotation[0] | rotation[1] | rotation[2]) == 0) {
        PUPPYPRINT_ADD_COUNTER(gPuppyCallCounter.matrix);
        PUPPYPRINT_ADD_COUNTER(gPuppyCallCounter.matrix);
        PUPPYPRINT_ADD_COUNTER(gPuppyCallCounter.matrix);
        PUPPYPRINT_ADD_COUNTER(gPuppyCallCounter.matrix);
        mtxf_copy(dest, src);
        linear_mtxf_mul_vec3f_and_translate(src, dest[3], translation);
    } else if ((rotation[0] | rotation[1]) == 0) {
        geo_rotate_z_and_translate_and_mul(rotation[2], translation, dest, src);
    } else {
        mtxf_rotate_xyz_and_translate_and_mul(rotation, translation, dest, src);
    }
}

static inline void geo_transform_arena_bully_joint(Mat4 *matrices, s32 joint, Vec3f translation,
                                                   Vec3s rotation) {
    const struct ArenaBullyMatrixLink *link = &sArenaBullyMatrixLinks[joint];
    geo_arena_bully_transform(matrices[link->matrix], matrices[link->parent], translation, rotation);
}

static void geo_draw_arena_bully_foot(Mat4 *matrices, s32 hip, f32 side, s32 xFrame, s32 yFrame,
                                      const Gfx *displayList) {
    Vec3f translation = { 0.0f, 0.0f, side };
    Vec3s rotation = { 0, 0, geo_arena_bully_angle(hip, 2, 0) };
    geo_transform_arena_bully_joint(matrices, hip, translation, rotation);

    rotation[2] = geo_arena_bully_angle(hip + 1, 2, gCurrAnimFrame);
    geo_transform_arena_bully_joint(matrices, hip + 1, gVec3fZero, rotation);

    vec3f_set(translation, 146.0f, 0.0f, 0.0f);
    // Only the first ankle animates X during clip 2. Both ankle Y channels animate there.
    vec3s_set(rotation, geo_arena_bully_angle(hip + 2, 0, xFrame),
              geo_arena_bully_angle(hip + 2, 1, yFrame),
              geo_arena_bully_angle(hip + 2, 2, gCurrAnimFrame));
    geo_transform_arena_bully_joint(matrices, hip + 2, translation, rotation);

    s32 previousDepth = gMatStackIndex;
    gMatStackIndex = previousDepth + ARENA_BULLY_ANKLE_MATRIX - 1;
    inc_mat_stack();
    geo_append_display_list((void *) displayList, LAYER_OPAQUE);
    gMatStackIndex = previousDepth;
}

static s32 geo_try_draw_arena_bully(struct GraphNodeScale *scale) {
    struct GraphNodeObject *object = gCurGraphNodeObject;
    if (object == NULL || object == &gMirrorMario || gCurGraphNodeHeldObject != NULL
        || gCurGraphNodeCamera == NULL || gCurrAnimAttribute == NULL || gCurrAnimData == NULL
        || object->sharedChild == NULL
        || object->sharedChild
               != gLoadedGraphNodes[gCurrLevelNum == LEVEL_BOWSER_3 ? BOWSER_ARENA_MODEL_BULLY
                                                                    : MODEL_BULLY]
        || scale->node.parent != object->sharedChild || scale->node.next != &scale->node
        || scale->displayList != NULL) {
        return FALSE;
    }

    struct GraphNodeAnimatedPart *root = (struct GraphNodeAnimatedPart *) scale->node.children;
    const struct Animation *animation = object->animInfo.curAnim;
    if (root == NULL || root->node.next != &root->node
        || root->node.type != GRAPH_NODE_TYPE_ANIMATED_PART
        || (root->node.flags & (GRAPH_RENDER_ACTIVE | GRAPH_RENDER_CHILDREN_FIRST))
               != GRAPH_RENDER_ACTIVE
        || root->displayList != NULL || animation == NULL
        || animation->unusedBoneCount != ARENA_BULLY_JOINT_COUNT || gCurrAnimFrame < 0
        || gCurrAnimFrame >= animation->loopEnd
        || gCurrAnimAttribute != segmented_to_virtual(animation->index)
        || gCurrAnimData != segmented_to_virtual(animation->values)) {
        return FALSE;
    }

    // Match the asset identity before using the sparse channel layout.
    s32 clip;
    switch (animation->loopEnd) {
        case 24:
            clip = 0;
            break;
        case 10:
            clip = 1;
            break;
        case 22:
            clip = 2;
            break;
        case 12:
            clip = 3;
            break;
        default:
            return FALSE;
    }
    const struct Animation *const *clips =
        segmented_to_virtual((gCurrLevelNum == LEVEL_BOWSER_3 ? bowser_arena_bully_seg5_anims_0500470C
                                                              : bully_seg5_anims_0500470C));
    if (animation != segmented_to_virtual(clips[clip])) {
        return FALSE;
    }

    s32 depth = gMatStackIndex;
    Mat4 *matrices = &gMatStack[depth];
    Vec3f translation = { root->translation[0], root->translation[1], root->translation[2] };
    Vec3s rotation = { 0, geo_arena_bully_angle(ARENA_BULLY_ROOT, 1, 0), 0 };
    u16 *translationAttributes = gCurrAnimAttribute;
    for (s32 axis = 0; axis < 3; axis++) {
        translation[axis] +=
            gCurrAnimData[retrieve_animation_index(gCurrAnimFrame, &translationAttributes)]
            * gCurrAnimTranslationMultiplier;
    }
    gCurrAnimType = ANIM_TYPE_ROTATION;
    geo_transform_arena_bully_joint(matrices, ARENA_BULLY_ROOT, translation, rotation);
    s32 pelvisFrame = (clip == 2 || clip == 3) ? gCurrAnimFrame : 0;
    vec3s_set(rotation, 0, 0, geo_arena_bully_angle(ARENA_BULLY_PELVIS, 2, pelvisFrame));
    geo_transform_arena_bully_joint(matrices, ARENA_BULLY_PELVIS, gVec3fZero, rotation);

    // The feet have identity end joints. For distant walks, draw both from the pelvis.
    s32 pairedFeet = gCurrLevelNum == LEVEL_BOWSER_3 && clip == 0
                     && object->cameraToObject[2] < -ARENA_BULLY_FEET_DEPTH;
    if (!pairedFeet) {
        s32 ankleFrame = clip == 2 ? gCurrAnimFrame : 0;
        geo_draw_arena_bully_foot(matrices, ARENA_BULLY_FIRST_HIP, 75.0f, ankleFrame, ankleFrame,
                                  (gCurrLevelNum == LEVEL_BOWSER_3 ? bowser_arena_bully_seg5_dl_05003708
                                                                   : bully_seg5_dl_05003708));
        geo_draw_arena_bully_foot(matrices, ARENA_BULLY_SECOND_HIP, -75.0f, 0, ankleFrame,
                                  (gCurrLevelNum == LEVEL_BOWSER_3 ? bowser_arena_bully_seg5_dl_050037A0
                                                                   : bully_seg5_dl_050037A0));
    }

    // The body, eyes and horns have identity joints in all four clips. Keep the pelvis
    // matrix live across the body's billboard so the paired feet and face can share it.
    gMatStackIndex = depth + ARENA_BULLY_PELVIS_MATRIX - 1;
    inc_mat_stack();
    if (pairedFeet) {
        geo_append_display_list((void *) bowser_arena_bully_walk_feet[gCurrAnimFrame], LAYER_OPAQUE);
    }
    geo_arena_billboard(matrices[ARENA_BULLY_BILLBOARD_MATRIX], matrices[ARENA_BULLY_PELVIS_MATRIX],
                        gVec3fZero, object->scale, gCurGraphNodeCamera->roll);
    inc_mat_stack();
    geo_append_display_list((void *) (gCurrLevelNum == LEVEL_BOWSER_3
                                          ? bowser_arena_bully_seg5_dl_05003D40
                                          : bully_seg5_dl_05003D40),
                            LAYER_ALPHA);
    gMatStackIndex--;
    geo_append_display_list((void *) (gCurrLevelNum == LEVEL_BOWSER_3
                                          ? bowser_arena_bully_seg5_dl_05000398
                                          : bully_seg5_dl_05000398),
                            LAYER_OPAQUE);
    geo_append_display_list((void *) (gCurrLevelNum == LEVEL_BOWSER_3
                                          ? bowser_arena_bully_seg5_dl_05003FC8
                                          : bully_seg5_dl_05003FC8),
                            LAYER_ALPHA);
    gMatStackIndex = depth;

    gCurrAnimAttribute = translationAttributes + ARENA_BULLY_JOINT_COUNT * RIG_ROTATION_ATTRIBUTES;
    return TRUE;
}
