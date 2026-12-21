#include <PR/ultratypes.h>

#include "sm64.h"
#include "geo_misc.h"

#include "area.h"
#include "castle_lobby_finale.h"
#include "engine/math_util.h"
#include "engine/surface_query.h"
#include "level_update.h"
#include "levels/castle_inside/header.h"
#include "levels/ending/header.h"
#include "levels/rr/header.h"
#include "mario.h"
#include "mario_actions_cutscene.h"
#include "memory.h"
#include "object_list_processor.h"
#include "rendering_graph_node.h"
#include "save_file.h"
#include "segment2.h"

Gfx *geo_castle_lobby_guest_alpha(s32 callContext, struct GraphNode *node, UNUSED Mat4 mtx) {
    if (callContext != GEO_CONTEXT_RENDER) {
        return NULL;
    }
    Gfx *dl = alloc_display_list(2 * sizeof(*dl));
    if (dl == NULL) {
        return NULL;
    }
    struct GraphNodeGenerated *generated = (struct GraphNodeGenerated *) node;
    SET_GRAPH_NODE_LAYER(generated->fnNode.node.flags, generated->parameter & 0xFF);
    s32 alpha = generated->parameter & 0x100 ? 255 : gCurGraphNodeObjectNode->oOpacity;
    gDPSetEnvColor(dl, 255, 255, 255, alpha);
    gSPEndDisplayList(dl + 1);
    return dl;
}

Gfx *geo_switch_castle_lobby_guest_opacity(s32 callContext, struct GraphNode *node, UNUSED Mat4 mtx) {
    if (callContext == GEO_CONTEXT_RENDER) {
        struct GraphNodeSwitchCase *switchCase = (struct GraphNodeSwitchCase *) node;
        switchCase->selectedCase = gCurGraphNodeObjectNode->oOpacity < 255;
    }
    return NULL;
}

Gfx *geo_castle_lobby_sunbeam_alpha(s32 callContext, struct GraphNode *node, UNUSED Mat4 mtx) {
    if (callContext != GEO_CONTEXT_RENDER) {
        return NULL;
    }
    Gfx *dl = alloc_display_list(3 * sizeof(*dl));
    if (dl == NULL) {
        return NULL;
    }
    SET_GRAPH_NODE_LAYER(node->flags, LAYER_OPAQUE);
    gDPPipeSync(dl);
    gDPSetEnvColor(dl + 1, 255, 255, 255, castle_lobby_finale_sun_alpha());
    gSPEndDisplayList(dl + 2);
    return dl;
}

Gfx *geo_switch_castle_lobby_sunbeam(s32 callContext, struct GraphNode *node, UNUSED Mat4 mtx) {
    if (callContext == GEO_CONTEXT_RENDER) {
        struct GraphNodeSwitchCase *switchCase = (struct GraphNodeSwitchCase *) node;
        switchCase->selectedCase = castle_lobby_finale_sun_ready();
    }
    return NULL;
}

Gfx *geo_switch_mirror_snow_panel(s32 callContext, struct GraphNode *node, UNUSED Mat4 mtx) {
    if (callContext == GEO_CONTEXT_RENDER) {
        ((struct GraphNodeSwitchCase *) node)->selectedCase = gCastleMirrorLost;
    }
    return NULL;
}

Gfx *geo_switch_clock_glass(s32 callContext, struct GraphNode *node, UNUSED Mat4 mtx) {
    if (callContext == GEO_CONTEXT_RENDER) {
        ((struct GraphNodeSwitchCase *) node)->selectedCase =
            gCastleClock.broken && !gCastleClock.blocked;
    }
    return NULL;
}

Gfx *geo_switch_castle_lobby_rejection(s32 callContext, struct GraphNode *node, UNUSED Mat4 mtx) {
    if (callContext == GEO_CONTEXT_RENDER) {
        struct GraphNodeSwitchCase *switchCase = (struct GraphNodeSwitchCase *) node;
        switchCase->selectedCase = castle_secret_lobby_rejection_dialog() >= 0;
    }
    return NULL;
}

/**
 * @file geo_misc.c
 * This file contains miscellaneous geo_asm scripts.
 *
 * In particular, it builds:
 *   - the light that shows the player where to look for Tower of the Wing Cap,
 *   - the flying carpets seen in Rainbow Ride, and
 *   - the end screen displaying Peach's delicious cake.
 */

#define NUM_FLYING_CARPET_VERTICES 21
extern const s16 flying_carpet_static_vertex_data[NUM_FLYING_CARPET_VERTICES];

static s16 sCurAreaTimer = 1;
static s16 sPrevAreaTimer = 0;
static s16 sFlyingCarpetRippleTimer = 0;

s8 gFlyingCarpetState;

// The carpet is exactly the six look-up warp triangles. Move only the loaded
// surfaces, leaving the terrain data and the stairwell beneath the lobby intact.
void castle_open_carpet_hole(void) {
    for (s32 z = GET_CELL_COORD(461); z <= GET_CELL_COORD(973); z++) {
        for (s32 x = GET_CELL_COORD(-1279); x <= GET_CELL_COORD(-767); x++) {
            struct SurfaceQueryIterator floors =
                surface_query_cell(x, z, SPATIAL_PARTITION_FLOORS, SURFACE_QUERY_STATIC);
            struct Surface *floor;
            while ((floor = surface_query_next(&floors)) != NULL) {
                if (floor->type == SURFACE_LOOK_UP_WARP) {
                    // Keep the original conservative upper bound for sorted queries.
                    floor->lowerY = -360 - SURFACE_VERTICAL_BUFFER;
                    floor->vertex1[1] = floor->vertex2[1] = floor->vertex3[1] = -360;
                    floor->originOffset = 360.0f;
                }
            }
        }
    }
    gStaticSurfaceGeneration++;
    gCastleCarpetBroken = TRUE;
}

Gfx *geo_switch_castle_carpet(s32 callContext, struct GraphNode *node, UNUSED Mat4 mtx) {
    if (callContext == GEO_CONTEXT_RENDER) {
        ((struct GraphNodeSwitchCase *) node)->selectedCase = gCastleCarpetBroken;
    }
    return NULL;
}

#define NUM_STARS_REQUIRED_FOR_WING_CAP_LIGHT 10
s32 castle_lobby_light_active(void) {
    return !gCastleCarpetBroken && gHudDisplay.stars >= NUM_STARS_REQUIRED_FOR_WING_CAP_LIGHT
           && !(save_file_get_flags() & SAVE_FLAG_HAVE_WING_CAP);
}

/**
 * Create a display list for the light in the castle lobby that shows the
 * player where to look to enter Tower of the Wing Cap.
 */
Gfx *geo_exec_inside_castle_light(s32 callContext, struct GraphNode *node, UNUSED Mat4 mtx) {
    Gfx *displayListHead = NULL;
    Gfx *displayList = NULL;

    if (callContext == GEO_CONTEXT_RENDER) {
        if (castle_lobby_light_active()) {
            displayList = alloc_display_list(2 * sizeof(*displayList));

            if (displayList == NULL) {
                return NULL;
            } else {
                displayListHead = displayList;
            }

            struct GraphNodeGenerated *generatedNode = (struct GraphNodeGenerated *) node;
            SET_GRAPH_NODE_LAYER(generatedNode->fnNode.node.flags, LAYER_TRANSPARENT);

            gSPDisplayList(displayListHead++, dl_castle_lobby_wing_cap_light);
            gSPEndDisplayList(displayListHead);
        }
    }

    return displayList;
}
#undef NUM_STARS_REQUIRED_FOR_WING_CAP_LIGHT

/**
 * Update static timer variables that control the flying carpets' ripple effect.
 */
Gfx *geo_exec_flying_carpet_timer_update(s32 callContext, UNUSED struct GraphNode *node,
                                         UNUSED Mat4 mtx) {
    if (callContext != GEO_CONTEXT_RENDER) {
        sFlyingCarpetRippleTimer = 0;
        sPrevAreaTimer = gAreaUpdateCounter - 1;
        sCurAreaTimer = gAreaUpdateCounter;
        gFlyingCarpetState = FLYING_CARPET_IDLE;
    } else {
        sPrevAreaTimer = sCurAreaTimer;
        sCurAreaTimer = gAreaUpdateCounter;
        if (sPrevAreaTimer != sCurAreaTimer) {
            sFlyingCarpetRippleTimer += 0x400;
        }
    }

    return NULL;
}

/**
 * Create a display list for a flying carpet with dynamic ripples.
 */
Gfx *geo_exec_flying_carpet_create(s32 callContext, struct GraphNode *node, UNUSED Mat4 mtx) {
    s16 n, row, col, x, y, z, tx, ty;
    Vtx *verts;
    struct GraphNodeGenerated *generatedNode = (struct GraphNodeGenerated *) node;

    s16 *vertexData = segmented_to_virtual(&flying_carpet_static_vertex_data);
    Gfx *displayList = NULL;
    Gfx *displayListHead = NULL;
    struct Object *curGraphNodeObject;

    if (callContext == GEO_CONTEXT_RENDER) {
        verts = alloc_display_list(NUM_FLYING_CARPET_VERTICES * sizeof(*verts));
        displayList = alloc_display_list(7 * sizeof(*displayList));
        displayListHead = displayList;

        if (verts == NULL || displayList == NULL) {
            return NULL;
        }

        SET_GRAPH_NODE_LAYER(generatedNode->fnNode.node.flags, LAYER_OPAQUE);

        for (n = 0; n <= 20; n++) {
            row = n / 3;
            col = n % 3;

            x = vertexData[n * 4 + 0];
            y = round_float(sins(sFlyingCarpetRippleTimer + (row << 12) + (col << 14)) * 20.0f);
            z = vertexData[n * 4 + 1];
            tx = vertexData[n * 4 + 2];
            ty = vertexData[n * 4 + 3];

            make_vertex(verts, n, x, y, z, tx, ty, 0, 127, 0, 255);
        }

        gSPDisplayList(displayListHead++, dl_flying_carpet_begin);

        // The forward half.
        gSPVertex(displayListHead++, verts, 12, 0);
        gSPDisplayList(displayListHead++, dl_flying_carpet_model_half);

        // The back half.
        gSPVertex(displayListHead++, verts + 9, 12, 0);
        gSPDisplayList(displayListHead++, dl_flying_carpet_model_half);

        gSPDisplayList(displayListHead++, dl_flying_carpet_end);
        gSPEndDisplayList(displayListHead);

        curGraphNodeObject = (struct Object *) gCurGraphNodeObject;
        if (gMarioObject->platform == curGraphNodeObject) {
            gFlyingCarpetState = FLYING_CARPET_MOVING_WITH_MARIO;
        } else if (curGraphNodeObject->oForwardVel != 0.0f) {
            gFlyingCarpetState = FLYING_CARPET_MOVING_WITHOUT_MARIO;
        } else {
            gFlyingCarpetState = FLYING_CARPET_IDLE;
        }
    }

    return displayList;
}

/**
 * Create a display list for the end screen with Peach's delicious cake.
 */
Gfx *geo_exec_cake_end_screen(s32 callContext, struct GraphNode *node, UNUSED Mat4 mtx) {
    struct GraphNodeGenerated *generatedNode = (struct GraphNodeGenerated *) node;
    Gfx *displayList = NULL;
    Gfx *displayListHead = NULL;

    if (callContext == GEO_CONTEXT_RENDER) {
        displayList = alloc_display_list(3 * sizeof(*displayList));
        if (displayList == NULL) {
            return NULL;
        }
        displayListHead = displayList;

        SET_GRAPH_NODE_LAYER(generatedNode->fnNode.node.flags, LAYER_OPAQUE);
#if MULTILANG
        gSPDisplayList(displayListHead++, dl_cake_end_screen);
#else
        gSPDisplayList(displayListHead++, dl_proj_mtx_fullscreen);
#endif
#if MULTILANG
#ifdef EU_CUSTOM_CAKE_FIX
        gSPDisplayList(displayListHead++, dl_cake_end_screen_eu_fix);
#else
        switch (eu_get_language()) {
            case LANGUAGE_ENGLISH:
                gSPDisplayList(displayListHead++, dl_cake_end_screen_eu_english);
                break;
            case LANGUAGE_FRENCH:
                gSPDisplayList(displayListHead++, dl_cake_end_screen_eu_french);
                break;
            case LANGUAGE_GERMAN:
                gSPDisplayList(displayListHead++, dl_cake_end_screen_eu_german);
                break;
        }
#endif
#else
        gSPDisplayList(displayListHead++, dl_cake_end_screen);
#endif
        gSPEndDisplayList(displayListHead);
    }

    return displayList;
}
