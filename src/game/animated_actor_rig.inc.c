// These three shared enemy models use immutable animation streams. The renderer
// keeps the native stream cursor, parent matrices and display-list order.
enum AnimatedActorRig {
    RIG_HEAVE_HO,
    RIG_SKEETER,
    RIG_CHUCKYA,
    RIG_COUNT,
};

#define HEAVE_HO_RIG_JOINTS 16
#define SKEETER_RIG_JOINTS 28
#define CHUCKYA_RIG_JOINTS 30
#define RIG_ROTATION_ATTRIBUTES 6
#define HEAVE_HO_MAX_CHANGING_CHANNELS 8

struct AnimatedRigClip {
    const u16 *index;
    const s16 *values;
    u32 checkedBases;
    u32 staticBases;
    Mat4 basis[8];
};

struct AnimatedActorTraversal {
    struct AnimatedRigClip *clip;
    enum AnimatedActorRig model;
    s32 nextJoint;
    s32 proxyFrame;
    const Vec3s *heaveHoRotation;
};

static struct AnimatedRigClip sActorRigClips[RIG_COUNT];
static struct AnimatedActorTraversal *sActorRig;
static struct {
    const u16 *index;
    const s16 *values;
    s32 changingCount;
    struct {
        u16 channel, start, last;
    } changing[HEAVE_HO_MAX_CHANGING_CHANNELS];
    Vec3s rotation[HEAVE_HO_RIG_JOINTS];
} sHeaveHoChannels;

static const Vec3s *geo_heave_ho_rotations(const struct AnimatedRigClip *clip) {
    if (sHeaveHoChannels.index != clip->index || sHeaveHoChannels.values != clip->values) {
        sHeaveHoChannels.index = clip->index;
        sHeaveHoChannels.values = clip->values;
        sHeaveHoChannels.changingCount = 0;
        const u16 *index = clip->index + RIG_ROTATION_ATTRIBUTES;
        for (s32 channel = 0; channel < HEAVE_HO_RIG_JOINTS * 3; channel++, index += 2) {
            s32 change = sHeaveHoChannels.changingCount;
            if (index[0] == 0 || (index[0] > 1 && change == HEAVE_HO_MAX_CHANGING_CHANNELS)) {
                sHeaveHoChannels.changingCount = -1;
                break;
            }
            sHeaveHoChannels.rotation[channel / 3][channel % 3] = clip->values[index[1]];
            if (index[0] > 1) {
                sHeaveHoChannels.changing[change].channel = channel;
                sHeaveHoChannels.changing[change].start = index[1];
                sHeaveHoChannels.changing[change].last = index[0] - 1;
                sHeaveHoChannels.changingCount++;
            }
        }
    }
    if (sHeaveHoChannels.changingCount < 0) {
        return NULL;
    }
    for (s32 i = 0; i < sHeaveHoChannels.changingCount; i++) {
        u16 channel = sHeaveHoChannels.changing[i].channel;
        s32 frame = MIN(gCurrAnimFrame, sHeaveHoChannels.changing[i].last);
        sHeaveHoChannels.rotation[channel / 3][channel % 3] =
            clip->values[sHeaveHoChannels.changing[i].start + frame];
    }
    return sHeaveHoChannels.rotation;
}

static s32 geo_apply_static_joint_basis(struct AnimatedRigClip *clip, s32 joint, Vec3f translation)
    __attribute__((noinline));
static s32 geo_apply_static_joint_basis(struct AnimatedRigClip *clip, s32 joint, Vec3f translation) {
    // Uncached joints use the original animation stream and transform.
    if ((u32) joint >= ARRAY_COUNT(clip->basis)) {
        return FALSE;
    }
    u32 bit = 1U << joint;
    Mat4 *basis = &clip->basis[joint];
    if (!(clip->checkedBases & bit)) {
        const u16 *index = gCurrAnimAttribute;
        clip->checkedBases |= bit;
        if (index[0] == 1 && index[2] == 1 && index[4] == 1) {
            Vec3s rotation = { clip->values[index[1]], clip->values[index[3]], clip->values[index[5]] };
            if (rotation[0] | rotation[1]) {
                Vec3f origin = { 0.0f, 0.0f, 0.0f };
                mtxf_rotate_xyz_and_translate(*basis, origin, rotation);
                clip->staticBases |= bit;
            }
        }
    }
    if (!(clip->staticBases & bit)) {
        return FALSE;
    }

    gCurrAnimAttribute += RIG_ROTATION_ATTRIBUTES;
    Mat4 *dest = &gMatStack[gMatStackIndex + 1];
    Mat4 *parent = &gMatStack[gMatStackIndex];
    // Use the same products and summation order as the native XYZ transform.
    PUPPYPRINT_ADD_COUNTER(gPuppyCallCounter.matrix);
    for (s32 axis = 0; axis < 3; axis++) {
        linear_mtxf_mul_vec3f(*parent, (*dest)[axis], (*basis)[axis]);
    }
    linear_mtxf_mul_vec3f_and_translate(*parent, (*dest)[3], translation);
    MTXF_END(*dest);
    return TRUE;
}

#define ACTOR_PLAN_CAPACITY 64
static struct {
    struct GraphNode *root;
    s32 count;
    struct {
        struct GraphNode *node;
        u8 depth;
    } parts[ACTOR_PLAN_CAPACITY];
} sActorPlan;

static s32 geo_compile_actor_plan(struct GraphNode *first, s32 depth) {
    struct GraphNode *node = first;
    do {
        if (sActorPlan.count == ACTOR_PLAN_CAPACITY
            || (node->flags & (GRAPH_RENDER_ACTIVE | GRAPH_RENDER_CHILDREN_FIRST))
                   != GRAPH_RENDER_ACTIVE
            || (node->type != GRAPH_NODE_TYPE_ANIMATED_PART && node->type != GRAPH_NODE_TYPE_BILLBOARD
                && node->type != GRAPH_NODE_TYPE_SWITCH_CASE
                && node->type != GRAPH_NODE_TYPE_GENERATED_LIST)) {
            return FALSE;
        }
        sActorPlan.parts[sActorPlan.count].node = node;
        sActorPlan.parts[sActorPlan.count++].depth = depth;
        if (node->type == GRAPH_NODE_TYPE_ANIMATED_PART && node->children != NULL
            && !geo_compile_actor_plan(node->children, depth + 1)) {
            return FALSE;
        }
    } while ((node = node->next) != first);
    return TRUE;
}

// Leg offsets refer to positions in the Skeeter animation stream, after root translation.
static const u8 sSkeeterLegStarts[] = { 2, 6, 10, 20 };
#define SKEETER_LEG_MESHES 3
#define SKEETER_SAMPLE_INTERVAL 4
#define CHUCKYA_DECORATION_START 5
#define RIG_PROXY_MIN_CAMERA_DEPTH 1550.0f
#define RIG_PROXY_MIN_PLAYER_DISTANCE 650.0f
#define SKEETER_LEG_MAX_PROJECTED_ERROR 1.5f

struct AnimatedRigProxy {
    const struct GraphNodeAnimatedPart *root;
    const u16 *index;
    const s16 *values;
    s32 frame;
    Mat4 mesh[SKEETER_LEG_MESHES];
};

static struct AnimatedRigProxy sSkeeterLegs[ARRAY_COUNT(sSkeeterLegStarts)];
static struct AnimatedRigProxy sChuckyaDecoration;

void geo_reset_animated_rig_plan(void) {
    sActorPlan.root = NULL;
    sHeaveHoChannels.index = NULL;
    sChuckyaDecoration.root = NULL;
    for (s32 i = 0; i < ARRAY_COUNT(sSkeeterLegs); i++) {
        sSkeeterLegs[i].root = NULL;
    }
    for (s32 i = 0; i < RIG_COUNT; i++) {
        sActorRigClips[i].index = NULL;
    }
}

static void geo_sample_rig_joint(const struct GraphNodeAnimatedPart *node, u16 **index, s32 frame,
                                 Mat4 dest, Mat4 parent) {
    Vec3f translation = { node->translation[0], node->translation[1], node->translation[2] };
    Vec3s rotation;
    for (s32 axis = 0; axis < 3; axis++) {
        rotation[axis] = gCurrAnimData[retrieve_animation_index(frame, index)];
    }
    mtxf_rotate_xyz_and_translate_and_mul(rotation, translation, dest, parent);
}

static void geo_push_rig_mesh(Mat4 local) {
    mtxf_mul(gMatStack[gMatStackIndex + 1], local, gMatStack[gMatStackIndex]);
    inc_mat_stack();
}

static s32 geo_rig_proxy_matches(const struct AnimatedRigProxy *proxy,
                                 const struct GraphNodeAnimatedPart *root, s32 frame) {
    return proxy->root == root && proxy->index == gCurrAnimAttribute && proxy->values == gCurrAnimData
           && proxy->frame == frame;
}

static void geo_set_rig_proxy_key(struct AnimatedRigProxy *proxy,
                                  const struct GraphNodeAnimatedPart *root, s32 frame) {
    proxy->root = root;
    proxy->index = gCurrAnimAttribute;
    proxy->values = gCurrAnimData;
    proxy->frame = frame;
}

static s32 geo_render_skeeter_leg(struct GraphNodeAnimatedPart *root, s32 slot, s32 frame)
    __attribute__((noinline));
static s32 geo_render_skeeter_leg(struct GraphNodeAnimatedPart *root, s32 slot, s32 frame) {
    struct GraphNodeAnimatedPart *part[SKEETER_LEG_MESHES + 1] = { root };
    for (s32 i = 1; i < ARRAY_COUNT(part); i++) {
        struct GraphNode *child = part[i - 1]->node.children;
        if (child == NULL || child->type != GRAPH_NODE_TYPE_ANIMATED_PART || child->next != child
            || (child->flags & (GRAPH_RENDER_ACTIVE | GRAPH_RENDER_CHILDREN_FIRST))
                   != GRAPH_RENDER_ACTIVE) {
            return FALSE;
        }
        part[i] = (struct GraphNodeAnimatedPart *) child;
    }
    if (root->displayList != NULL || part[SKEETER_LEG_MESHES]->node.children != NULL) {
        return FALSE;
    }

    struct AnimatedRigProxy *proxy = &sSkeeterLegs[slot];
    if (!geo_rig_proxy_matches(proxy, root, frame)) {
        Mat4 identity, hip;
        u16 *index = gCurrAnimAttribute;
        mtxf_identity(identity);
        geo_sample_rig_joint(root, &index, frame, hip, identity);
        for (s32 i = 0; i < SKEETER_LEG_MESHES; i++) {
            geo_sample_rig_joint(part[i + 1], &index, frame, proxy->mesh[i],
                                 i == 0 ? hip : proxy->mesh[i - 1]);
        }
        geo_set_rig_proxy_key(proxy, root, frame);
    }
    for (s32 i = 0; i < SKEETER_LEG_MESHES; i++) {
        struct GraphNodeAnimatedPart *mesh = part[i + 1];
        if (mesh->displayList != NULL) {
            geo_push_rig_mesh(proxy->mesh[i]);
            geo_append_display_list(mesh->displayList, GET_GRAPH_NODE_LAYER(mesh->node.flags));
            gMatStackIndex--;
        }
    }
    gCurrAnimAttribute += ARRAY_COUNT(part) * RIG_ROTATION_ATTRIBUTES;
    return TRUE;
}

static s32 geo_render_chuckya_decoration(struct GraphNodeAnimatedPart *root) __attribute__((noinline));
static s32 geo_render_chuckya_decoration(struct GraphNodeAnimatedPart *root) {
    // The ornament consists of five joints leading to a billboard and a sibling
    // stem mesh attached to the second joint. The arms and their callback follow.
    struct GraphNodeAnimatedPart *part[5] = { root };
    for (s32 i = 1; i < ARRAY_COUNT(part); i++) {
        struct GraphNode *child = part[i - 1]->node.children;
        if (part[i - 1]->displayList != NULL || child == NULL
            || child->type != GRAPH_NODE_TYPE_ANIMATED_PART
            || (child->flags & (GRAPH_RENDER_ACTIVE | GRAPH_RENDER_CHILDREN_FIRST))
                   != GRAPH_RENDER_ACTIVE
            || (i != 2 && child->next != child)) {
            return FALSE;
        }
        part[i] = (struct GraphNodeAnimatedPart *) child;
    }
    struct GraphNode *tip = part[4]->node.children;
    struct GraphNode *stemNode = part[2]->node.next;
    if (part[4]->displayList != NULL || tip == NULL || tip->next != tip
        || tip->type != GRAPH_NODE_TYPE_BILLBOARD || stemNode == &part[2]->node
        || stemNode->next != &part[2]->node || stemNode->type != GRAPH_NODE_TYPE_ANIMATED_PART
        || stemNode->children != NULL
        || (stemNode->flags & (GRAPH_RENDER_ACTIVE | GRAPH_RENDER_CHILDREN_FIRST))
               != GRAPH_RENDER_ACTIVE) {
        return FALSE;
    }

    struct AnimatedRigProxy *proxy = &sChuckyaDecoration;
    if (!geo_rig_proxy_matches(proxy, root, 0)) {
        Mat4 a, b, branch;
        u16 *index = gCurrAnimAttribute;
        mtxf_identity(b);
        geo_sample_rig_joint(part[0], &index, 0, a, b);
        geo_sample_rig_joint(part[1], &index, 0, branch, a);
        geo_sample_rig_joint(part[2], &index, 0, a, branch);
        geo_sample_rig_joint(part[3], &index, 0, b, a);
        geo_sample_rig_joint(part[4], &index, 0, proxy->mesh[0], b);
        geo_sample_rig_joint((struct GraphNodeAnimatedPart *) stemNode, &index, 0, proxy->mesh[1],
                             branch);
        geo_set_rig_proxy_key(proxy, root, 0);
    }
    geo_push_rig_mesh(proxy->mesh[0]);
    geo_process_node_and_siblings(tip);
    gMatStackIndex--;
    struct GraphNodeAnimatedPart *stem = (struct GraphNodeAnimatedPart *) stemNode;
    if (stem->displayList != NULL) {
        geo_push_rig_mesh(proxy->mesh[1]);
        geo_append_display_list(stem->displayList, GET_GRAPH_NODE_LAYER(stemNode->flags));
        gMatStackIndex--;
    }
    gCurrAnimAttribute += (ARRAY_COUNT(part) + 1) * RIG_ROTATION_ATTRIBUTES;
    return TRUE;
}

// Estimated maximum foot-origin drift, in quarter world units at stock model
// scale, from the first frame in each four-frame interval of the three calm clips.
static const u8 sSkeeterFootError[3][49] = {
    { 0, 1, 1, 2, 0, 2, 3, 4, 0, 2, 4, 6, 0, 2, 4, 5, 0, 2, 3, 3, 0, 1, 1, 1, 0,
      1, 2, 3, 0, 2, 3, 4, 0, 2, 3, 4, 0, 2, 3, 4, 0, 2, 3, 4, 0, 1, 2, 2, 0 },
    { 0, 68, 144, 195, 0, 72, 132, 176, 0, 40, 105, 178, 0, 58, 139, 204, 0, 27, 47 },
    { 0, 15, 31, 47, 0, 6, 14, 26, 0, 15, 31, 47, 0, 6, 14, 26, 0, 15, 32, 47,
      0, 3,  7,  11, 0, 7, 14, 22, 0, 9,  17, 25, 0, 8, 14, 20, 0, 14, 29 },
};

static s32 geo_actor_rig_proxy_frame(const struct Object *obj, s32 clipIndex,
                                     enum AnimatedActorRig model) {
    f32 depth = -obj->header.gfx.cameraToObject[2];
    if (model == RIG_HEAVE_HO || !(depth >= RIG_PROXY_MIN_CAMERA_DEPTH) || obj->oInteractStatus != 0
        || gMarioObject == NULL || !(obj->oDistanceToMario >= RIG_PROXY_MIN_PLAYER_DISTANCE)) {
        return -1;
    }

    // A Skeeter returning home can replace its AI distance with a large sentinel.
    // Keep the full pose whenever Mario is actually within interaction range.
    f32 dx = obj->oPosX - gMarioObject->oPosX;
    f32 dy = obj->oPosY - gMarioObject->oPosY;
    f32 dz = obj->oPosZ - gMarioObject->oPosZ;
    if (dx * dx + dy * dy + dz * dz < RIG_PROXY_MIN_PLAYER_DISTANCE * RIG_PROXY_MIN_PLAYER_DISTANCE) {
        return -1;
    }

    if (model == RIG_CHUCKYA) {
        if (obj->oAction == CHUCKYA_ACT_MOVING && obj->oCommonAnchorAction == 0 && clipIndex == 4) {
            return 0;
        }
        return -1;
    }

#ifndef DISABLE_SHADOWS
    if (clipIndex > 0 && (obj->oAction == SKEETER_ACT_IDLE || obj->oAction == SKEETER_ACT_WALK)) {
        if (obj->oMoveFlags
            & (OBJ_MOVE_LANDED | OBJ_MOVE_LEFT_GROUND | OBJ_MOVE_ENTERED_WATER | OBJ_MOVE_LEAVING_WATER
               | OBJ_MOVE_IN_AIR)) {
            return -1;
        }
        f32 scale = obj->header.gfx.scale[0];
        if (!(sShadowFocalPixels > 0.0f && scale > 0.0f && scale == obj->header.gfx.scale[1]
              && scale == obj->header.gfx.scale[2])) {
            return -1;
        }
        const u8 *errors = sSkeeterFootError[clipIndex - 1];
        if ((u32) gCurrAnimFrame < ARRAY_COUNT(sSkeeterFootError[0])
            && errors[gCurrAnimFrame] * 0.25f * scale * sShadowFocalPixels
                   <= SKEETER_LEG_MAX_PROJECTED_ERROR * depth) {
            return gCurrAnimFrame & ~(SKEETER_SAMPLE_INTERVAL - 1);
        }
    }
#endif
    return -1;
}

static struct AnimatedActorTraversal *geo_begin_animated_actor(struct Object *obj,
                                                               struct AnimatedActorTraversal *rig)
    __attribute__((noinline));
static struct AnimatedActorTraversal *geo_begin_animated_actor(struct Object *obj,
                                                               struct AnimatedActorTraversal *rig) {
    const struct Animation *animation = obj->header.gfx.animInfo.curAnim;
    struct GraphNode *model = obj->header.gfx.sharedChild;
    if (model == NULL || animation == NULL || gCurrAnimType < ANIM_TYPE_TRANSLATION
        || gCurrAnimType > ANIM_TYPE_NO_TRANSLATION || gCurGraphNodeHeldObject != NULL
        || obj->oHeldState != HELD_FREE || obj->header.gfx.node.children != NULL
        || (obj->header.gfx.node.flags & GRAPH_RENDER_BILLBOARD)) {
        return NULL;
    }

    // Model IDs and segment numbers are reused between levels. Require the
    // behavior and its stock animation table before reading any table entries.
    const void *animationTable = obj->oAnimations;
    s32 clipCount, jointCount;
    if (animationTable == heave_ho_seg5_anims_0501534C && model == gLoadedGraphNodes[MODEL_HEAVE_HO]
        && obj->behavior == segmented_to_virtual(bhvHeaveHo)) {
        rig->model = RIG_HEAVE_HO;
        clipCount = 3;
        jointCount = HEAVE_HO_RIG_JOINTS;
    } else if (animationTable == skeeter_seg6_anims_06007DE0
               && model == gLoadedGraphNodes[MODEL_SKEETER]
               && obj->behavior == segmented_to_virtual(bhvSkeeter)) {
        rig->model = RIG_SKEETER;
        clipCount = 4;
        jointCount = SKEETER_RIG_JOINTS;
    } else if (animationTable == chuckya_seg8_anims_0800C070
               && model == gLoadedGraphNodes[MODEL_CHUCKYA]
               && obj->behavior == segmented_to_virtual(bhvChuckya)) {
        rig->model = RIG_CHUCKYA;
        clipCount = 6;
        jointCount = CHUCKYA_RIG_JOINTS;
    } else {
        return NULL;
    }
    if (animation->unusedBoneCount != jointCount || gCurrAnimFrame < 0
        || gCurrAnimFrame >= animation->loopEnd
        || gCurrAnimAttribute != segmented_to_virtual(animation->index)
        || gCurrAnimData != segmented_to_virtual(animation->values)) {
        return NULL;
    }

    const struct Animation *const *animations = segmented_to_virtual(animationTable);
    s32 clipIndex = 0;
    while (clipIndex < clipCount && animation != segmented_to_virtual(animations[clipIndex])) {
        clipIndex++;
    }
    if (clipIndex == clipCount) {
        return NULL;
    }

    struct AnimatedRigClip *clip = &sActorRigClips[rig->model];
    if (clip->index != gCurrAnimAttribute || clip->values != gCurrAnimData) {
        clip->index = gCurrAnimAttribute;
        clip->values = gCurrAnimData;
        clip->checkedBases = 0;
        clip->staticBases = 0;
    }
    rig->clip = clip;
    rig->nextJoint = 0;
    rig->heaveHoRotation = rig->model == RIG_HEAVE_HO ? geo_heave_ho_rotations(clip) : NULL;
    rig->proxyFrame = geo_actor_rig_proxy_frame(obj, clipIndex, rig->model);
    return rig;
}
