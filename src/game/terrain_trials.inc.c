#include "levels/bob/header.h"
#include "levels/wdw/header.h"

#include "levels/jrb/header.h"
#include "levels/lll/header.h"
#include "levels/wf/header.h"

static const struct {
    s16 level;
    s16 area;
    const Gfx *full;
    const Gfx *lightsOnly;
    s32 layer;
    Vec3f minimum;
    Vec3f maximum;
} sTerrainRooms[] = {
    { LEVEL_LLL,
      1,
      lll_seg7_dl_070138F8,
      NULL,
      LAYER_ALPHA,
      { -4103.0f, 299.0f, 3320.0f },
      { 1544.0f, 315.0f, 3848.0f } },
    { LEVEL_LLL,
      2,
      lll_seg7_dl_070255D8,
      NULL,
      LAYER_TRANSPARENT,
      { -2920.0f, -212.0f, -2920.0f },
      { 2921.0f, 5256.0f, 2921.0f } },
    { LEVEL_LLL,
      2,
      lll_seg7_dl_07025A48,
      NULL,
      LAYER_OPAQUE,
      { -621.0f, 7160.0f, -621.0f },
      { 622.0f, 7381.0f, 622.0f } },
    { LEVEL_LLL,
      2,
      lll_seg7_dl_07025BD8,
      NULL,
      LAYER_ALPHA,
      { -2781.0f, 428.0f, -1644.0f },
      { 2945.0f, 2399.0f, 59.0f } },
    { LEVEL_JRB,
      2,
      jrb_seg7_dl_0700FE48,
      jrb_seg7_dl_0700FE48_room_lights,
      LAYER_ALPHA,
      { -508.0f, -359.0f, 553.0f },
      { 1136.0f, 1266.0f, 3281.0f } },
    { LEVEL_JRB,
      2,
      jrb_seg7_dl_07010548,
      jrb_seg7_dl_07010548_room_lights,
      LAYER_OPAQUE,
      { -508.0f, -210.0f, 553.0f },
      { 1136.0f, 1266.0f, 3281.0f } },
    { LEVEL_WF,
      1,
      wf_seg7_dl_07005538,
      NULL,
      LAYER_TRANSPARENT_DECAL,
      { -2413.0f, 633.0f, -2948.0f },
      { 4027.0f, 2312.0f, 3694.0f } },
    { LEVEL_WF,
      1,
      wf_seg7_dl_07005690,
      NULL,
      LAYER_TRANSPARENT,
      { -1041.0f, 1323.0f, -1262.0f },
      { 3602.0f, 2952.0f, 1134.0f } },
};

Gfx *geo_draw_visible_terrain_room(s32 callContext, struct GraphNode *node, UNUSED void *context) {
    u32 room = ((struct GraphNodeGenerated *) node)->parameter;
    if (callContext == GEO_CONTEXT_RENDER && gCurGraphNodeMasterList != NULL
        && room < ARRAY_COUNT(sTerrainRooms) && gCurrLevelNum == sTerrainRooms[room].level
        && gCurrAreaIndex == sTerrainRooms[room].area) {
        const Gfx *list =
            geo_camera_box_in_view(sTerrainRooms[room].minimum, sTerrainRooms[room].maximum)
                ? sTerrainRooms[room].full
                : sTerrainRooms[room].lightsOnly;
        if (list != NULL) {
            geo_append_display_list((void *) list, sTerrainRooms[room].layer);
        }
    }
    return NULL;
}

static const f32 *terrain_camera_eye(s32 callContext) {
    if (callContext != GEO_CONTEXT_RENDER || gCurGraphNodeCamera == NULL
        || gCurGraphNodeCamFrustum == NULL || gCurGraphNodeCamera->rollScreen != 0) {
        return NULL;
    }
#ifdef VISUAL_DEBUG
    if (hitboxView) {
        return NULL;
    }
#endif
    return gCurGraphNodeCamera->pos;
}

static s32 terrain_is_distant(const f32 *eye, const Vec3f minimum, const Vec3f maximum, f32 threshold) {
    f32 distanceSquared = 0.0f;
    for (s32 axis = 0; axis < 3; axis++) {
        f32 gap = MAX(minimum[axis] - eye[axis], eye[axis] - maximum[axis]);
        gap = MAX(gap, 0.0f);
        distanceSquared += gap * gap;
    }
    return distanceSquared > threshold * threshold;
}

// Wall coverage was verified only within 20 units of each camera position.
static s32 terrain_wall_covers(const f32 *eye, f32 x, f32 y, f32 z) {
    return eye[0] >= x - 20 && eye[0] <= x + 20 && eye[1] >= y - 20 && eye[1] <= y + 20
           && eye[2] >= z - 20 && eye[2] <= z + 20 && gCurGraphNodeCamFrustum->near <= 100
           && gCurGraphNodeCamFrustum->halfFovHorizontal <= 1.25f
           && gCurGraphNodeCamFrustum->halfFovVertical <= 1.25f;
}

Gfx *geo_switch_bob_terrain(s32 callContext, struct GraphNode *node, UNUSED void *context) {
    static const Vec3f westMin = { -3503, 768, 111 }, westMax = { -3368, 896, 246 };
    static const Vec3f southMin = { 768, 0, 5888 }, southMax = { 768, 768, 7680 };
    struct GraphNodeSwitchCase *selection = (struct GraphNodeSwitchCase *) node;
    const f32 *eye = terrain_camera_eye(callContext);
    selection->selectedCase = 0;
    if (eye != NULL) {
        // The wall variant also simplifies the distant west section.
        if (terrain_wall_covers(eye, 1500, 2100, 0)) {
            selection->selectedCase = 4;
        } else {
            selection->selectedCase = terrain_is_distant(eye, westMin, westMax, 2200)
                                      + 2 * terrain_is_distant(eye, southMin, southMax, 2200);
        }
    }
    return NULL;
}

Gfx *geo_switch_wf_terrain(s32 callContext, struct GraphNode *node, UNUSED void *context) {
    static const Vec3f minimum = { -1023, 3584, -2767 }, maximum = { 1536, 3584, 1536 };
    struct GraphNodeSwitchCase *selection = (struct GraphNodeSwitchCase *) node;
    const f32 *eye = terrain_camera_eye(callContext);
    selection->selectedCase = 0;
    if (eye != NULL) {
        selection->selectedCase = terrain_wall_covers(eye, 3000, 2970, -1560)
                                      ? 2
                                      : terrain_is_distant(eye, minimum, maximum, 1400);
    }
    return NULL;
}

Gfx *geo_switch_wdw_far_terrain(s32 callContext, struct GraphNode *node, void *context) {
    static const Vec3f minimum = { -2943, 0, 2944 }, maximum = { -2431, 3328, 4224 };
    struct GraphNodeSwitchCase *selection = (struct GraphNodeSwitchCase *) node;
    const f32 *eye = terrain_camera_eye(callContext);
    geo_switch_wdw_overhead_terrain(callContext, node, context);
    if (eye != NULL && terrain_is_distant(eye, minimum, maximum, 2200)) {
        selection->selectedCase += 2;
    }
    return NULL;
}

extern const Gfx jrb_seg7_dl_07007570_culled_reuse[];

static s32 geo_reuse_tunnel_texture(struct GraphNodeDisplayList *node) {
    if (gCurrLevelNum == LEVEL_JRB && gCurrAreaIndex == 1 && gCurGraphNodeObject == NULL
        && gCurGraphNodeMasterList != NULL && node->displayList == jrb_seg7_dl_07007570_culled
        && gCurGraphNodeMasterList->listHeads[LAYER_OPAQUE] != NULL
        && gCurGraphNodeMasterList->listTails[LAYER_OPAQUE]->displayList
               == jrb_seg7_dl_070058C8_culled) {
        geo_append_display_list((void *) jrb_seg7_dl_07007570_culled_reuse, LAYER_OPAQUE);
        if (node->node.children != NULL) {
            geo_process_node_and_siblings(node->node.children);
        }
        return TRUE;
    }
    return FALSE;
}
