#include <ultra64.h>

#include "sm64.h"
#include "rendering_graph_node.h"
#include "mario_misc.h"
#include "skybox.h"
#include "engine/math_util.h"
#include "camera.h"
#include "envfx_snow.h"
#include "level_geo.h"
#include "area.h"
#include "level_table.h"
#include "envfx_bubbles.h"

/**
 * Geo function that generates a displaylist for environment effects such as
 * snow or jet stream bubbles.
 */
Gfx *geo_envfx_main(s32 callContext, struct GraphNode *node, Mat4 mtxf) {
    Vec3s marioPos;
    Vec3s camFrom;
    Vec3s camTo;
    Gfx *particleList;
    Gfx *gfx = NULL;

    if (callContext == GEO_CONTEXT_RENDER && gCurGraphNodeCamera != NULL) {
        struct GraphNodeGenerated *execNode = (struct GraphNodeGenerated *) node;
        // The upper half tracks the last update, the lower half holds the effect mode.
        u32 *params = &execNode->parameter;

        if (GET_HIGH_U16_OF_32(*params) != gAreaUpdateCounter) {
            s32 effectMode = GET_LOW_U16_OF_32(*params);

            // A skipped draw must not advance particles again during a second render pass.
            SET_HIGH_U16_OF_32(*params, gAreaUpdateCounter);
            // Mission 1 has no emitter. In later missions, a distant emitter
            // also requests zero bubbles; neither case needs effect setup.
            if (gCurrLevelNum == LEVEL_JRB && effectMode == ENVFX_JETSTREAM_BUBBLES
                && (gCurrActNum == 1 || gEnvFxBubbleConfig[ENVFX_STATE_PARTICLECOUNT] == 0)) {
                return NULL;
            }

            vec3f_to_vec3s(camTo, gCurGraphNodeCamera->focus);
            vec3f_to_vec3s(camFrom, gCurGraphNodeCamera->pos);
            vec3f_to_vec3s(marioPos, gPlayerCameraState->pos);
            particleList = envfx_update_particles(effectMode, marioPos, camTo, camFrom);
            if (particleList != NULL) {
                struct {
                    Gfx commands[2];
                    Mtx modelview;
                } *draw = alloc_display_list(sizeof(*draw));
                if (draw == NULL) {
                    return NULL;
                }
                gfx = draw->commands;
                mtxf_to_mtx(&draw->modelview, mtxf);
                gSPMatrix(&gfx[0], VIRTUAL_TO_PHYSICAL(&draw->modelview),
                          G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_NOPUSH);
                gSPBranchList(&gfx[1], VIRTUAL_TO_PHYSICAL(particleList));
                SET_GRAPH_NODE_LAYER(execNode->fnNode.node.flags, LAYER_OCCLUDE_SILHOUETTE_ALPHA);
            }
        }
    } else if (callContext == GEO_CONTEXT_AREA_INIT
               || (callContext == GEO_CONTEXT_AREA_UNLOAD && gCurrLevelNum == LEVEL_DDD)) {
        // DDD's instant warp changes jet timing without changing the effect mode.
        envfx_reset();
    }

    return gfx;
}

/**
 * Geo function that generates a displaylist for the skybox. Can be assigned
 * as the function of a GraphNodeBackground.
 */
Gfx *geo_skybox_main(s32 callContext, struct GraphNode *node, UNUSED Mat4 *mtx) {
    Gfx *gfx = NULL;
    struct GraphNodeBackground *backgroundNode = (struct GraphNodeBackground *) node;

    if (callContext == GEO_CONTEXT_AREA_LOAD) {
        backgroundNode->unused = 0;
#ifndef L3DEX2_ALONE
    } else if (callContext == GEO_CONTEXT_RENDER) {
        struct GraphNodeCamera *camNode = (struct GraphNodeCamera *) gCurGraphNodeRoot->views[0];
        struct GraphNodePerspective *camFrustum =
            (struct GraphNodePerspective *) camNode->fnNode.node.parent;
        gfx = create_skybox_facing_camera(0, backgroundNode->background, camFrustum->fov,
                                          gLakituState.pos, gLakituState.focus);
#endif
    }

    return gfx;
}
