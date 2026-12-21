#include <ultra64.h>

/**
 * @file debug_box.c
 * Draws 3D boxes for debugging purposes
 * Originally written by Synray, modified by Fazana.
 *
 * Pass a center, half-extents and shape flags to debug_box(). The rotated
 * and corner-based variants accept the same flags. See debug_box.h.
 */

#include "sm64.h"
#include "game/game_init.h"
#include "game_options_runtime.h"
#include "game/geo_misc.h"
#include "engine/math_util.h"
#include "engine/colors.h"
#include "area.h"
#include "level_update.h"
#include "print.h"
#include "engine/surface_collision.h"
#include "engine/surface_load.h"
#include "engine/surface_query.h"
#include "object_list_processor.h"
#include "behavior_data.h"

#include "debug_box.h"

#ifdef VISUAL_DEBUG

static const Vtx debug_box_mesh[32] = {
    { { { 0, 0, -100 }, 0, ST_B(0, 32), { 0x00, 0x00, 0x00, 0xFF } } },
    { { { 50, 100, -87 }, 0, ST_B(0, 32), { 0x00, 0x00, 0x00, 0xFF } } },
    { { { 50, 0, -87 }, 0, ST_B(0, 32), { 0x00, 0x00, 0x00, 0xFF } } },
    { { { 0, 100, -100 }, 0, ST_B(0, 32), { 0x00, 0x00, 0x00, 0xFF } } },
    { { { -50, 0, -87 }, 0, ST_B(0, 32), { 0x00, 0x00, 0x00, 0xFF } } },
    { { { -50, 100, -87 }, 0, ST_B(0, 32), { 0x00, 0x00, 0x00, 0xFF } } },
    { { { -87, 0, -50 }, 0, ST_B(0, 32), { 0x00, 0x00, 0x00, 0xFF } } },
    { { { -87, 100, -50 }, 0, ST_B(0, 32), { 0x00, 0x00, 0x00, 0xFF } } },
    { { { -100, 0, 0 }, 0, ST_B(0, 32), { 0x00, 0x00, 0x00, 0xFF } } },
    { { { -100, 100, 0 }, 0, ST_B(0, 32), { 0x00, 0x00, 0x00, 0xFF } } },
    { { { -87, 0, 50 }, 0, ST_B(0, 32), { 0x00, 0x00, 0x00, 0xFF } } },
    { { { -87, 100, 50 }, 0, ST_B(0, 32), { 0x00, 0x00, 0x00, 0xFF } } },
    { { { -50, 0, 87 }, 0, ST_B(0, 32), { 0x00, 0x00, 0x00, 0xFF } } },
    { { { -50, 100, 87 }, 0, ST_B(0, 32), { 0x00, 0x00, 0x00, 0xFF } } },
    { { { 0, 0, 100 }, 0, ST_B(0, 32), { 0x00, 0x00, 0x00, 0xFF } } },
    { { { 0, 100, 100 }, 0, ST_B(0, 32), { 0x00, 0x00, 0x00, 0xFF } } },
    { { { 50, 0, 87 }, 0, ST_B(0, 32), { 0x00, 0x00, 0x00, 0xFF } } },
    { { { 50, 100, 87 }, 0, ST_B(0, 32), { 0x00, 0x00, 0x00, 0xFF } } },
    { { { 87, 0, 50 }, 0, ST_B(0, 32), { 0x00, 0x00, 0x00, 0xFF } } },
    { { { 87, 100, 50 }, 0, ST_B(0, 32), { 0x00, 0x00, 0x00, 0xFF } } },
    { { { 100, 0, 0 }, 0, ST_B(0, 32), { 0x00, 0x00, 0x00, 0xFF } } },
    { { { 100, 100, 0 }, 0, ST_B(0, 32), { 0x00, 0x00, 0x00, 0xFF } } },
    { { { 87, 0, -50 }, 0, ST_B(0, 32), { 0x00, 0x00, 0x00, 0xFF } } },
    { { { 87, 100, -50 }, 0, ST_B(0, 32), { 0x00, 0x00, 0x00, 0xFF } } },
    { { { -100, 0, 100 }, 0, ST_B(0, 32), { 0xFF, 0xFF, 0xFF, 0xFF } } },
    { { { -100, 100, 100 }, 0, ST_B(0, 32), { 0xFF, 0xFF, 0xFF, 0xFF } } },
    { { { -100, 100, -100 }, 0, ST_B(0, 32), { 0xFF, 0xFF, 0xFF, 0xFF } } },
    { { { 100, 0, 100 }, 0, ST_B(0, 32), { 0xFF, 0xFF, 0xFF, 0xFF } } },
    { { { -100, 0, -100 }, 0, ST_B(0, 32), { 0xFF, 0xFF, 0xFF, 0xFF } } },
    { { { 100, 100, -100 }, 0, ST_B(0, 32), { 0xFF, 0xFF, 0xFF, 0xFF } } },
    { { { 100, 100, 100 }, 0, ST_B(0, 32), { 0xFF, 0xFF, 0xFF, 0xFF } } },
    { { { 100, 0, -100 }, 0, ST_B(0, 32), { 0xFF, 0xFF, 0xFF, 0xFF } } },
};

static const Gfx dl_debug_box_verts[] = {
    gsSPVertex(debug_box_mesh, 32, 0),
    gsSP2Triangles(24, 25, 26, 0, 27, 25, 24, 0),
    gsSP2Triangles(28, 27, 24, 0, 24, 26, 28, 0),
    gsSP2Triangles(28, 26, 29, 0, 29, 26, 25, 0),
    gsSP2Triangles(29, 25, 30, 0, 27, 30, 25, 0),
    gsSP2Triangles(31, 30, 27, 0, 28, 31, 27, 0),
    gsSP2Triangles(28, 29, 31, 0, 31, 29, 30, 0),
    gsSPEndDisplayList(),
};

static const Gfx dl_debug_cylinder_verts[] = {
    gsSPVertex(debug_box_mesh, 24, 0),
    gsSP2Triangles(0, 1, 2, 0x0, 0, 3, 1, 0x0),
    gsSP2Triangles(4, 3, 0, 0x0, 4, 5, 3, 0x0),
    gsSP2Triangles(6, 5, 4, 0x0, 6, 7, 5, 0x0),
    gsSP2Triangles(8, 7, 6, 0x0, 8, 9, 7, 0x0),
    gsSP2Triangles(10, 9, 8, 0x0, 10, 11, 9, 0x0),
    gsSP2Triangles(12, 11, 10, 0x0, 12, 13, 11, 0x0),
    gsSP2Triangles(14, 13, 12, 0x0, 14, 15, 13, 0x0),
    gsSP2Triangles(16, 15, 14, 0x0, 16, 17, 15, 0x0),
    gsSP2Triangles(18, 17, 16, 0x0, 18, 19, 17, 0x0),
    gsSP2Triangles(20, 19, 18, 0x0, 20, 21, 19, 0x0),
    gsSP2Triangles(22, 21, 20, 0x0, 22, 23, 21, 0x0),
    gsSP2Triangles(2, 23, 22, 0x0, 2, 1, 23, 0x0),
    gsSP2Triangles(23, 1, 3, 0x0, 23, 3, 7, 0x0),
    gsSP2Triangles(3, 5, 7, 0x0, 7, 15, 23, 0x0),
    gsSP2Triangles(7, 11, 15, 0x0, 7, 9, 11, 0x0),
    gsSP2Triangles(11, 13, 15, 0x0, 15, 17, 19, 0x0),
    gsSP2Triangles(15, 19, 23, 0x0, 19, 21, 23, 0x0),
    gsSPEndDisplayList(),
};

u8 hitboxView = FALSE;
u8 surfaceView = FALSE;

/**
 * Internal struct containing box info
 */
struct DebugBox {
    u32 color;
    Vec3s center;
    Vec3s bounds;
    s16 yaw;
    u8 type;
};

static struct DebugBox sBoxes[MAX_DEBUG_BOXES];
static s16 sNumBoxes;

/**
 * The debug boxes' default transparency
 */
#define DBG_BOX_ALPHA 0x7F
/**
 * The debug boxes' default color. sCurBoxColor is reset to this every frame.
 */
#define DBG_BOX_DEF_COLOR 0xFF000000

/**
 * The color that new boxes will be drawn with.
 */
static u32 sCurBoxColor = DBG_BOX_DEF_COLOR | DBG_BOX_ALPHA;

/**
 * Sets up the RCP for drawing the boxes
 */
static const Gfx dl_debug_box_begin[] = {
    gsDPPipeSync(),
    gsDPSetRenderMode(G_RM_ZB_XLU_SURF, G_RM_NOOP2),
    gsSPClearGeometryMode(G_CULL_BACK),
    gsSPSetGeometryMode(G_ZBUFFER),
    gsSPTexture(0, 0, 0, G_TX_RENDERTILE, G_OFF),
    gsDPSetCombineLERP(0, 0, 0, ENVIRONMENT, 0, 0, 0, ENVIRONMENT, 0, 0, 0, ENVIRONMENT, 0, 0, 0,
                       ENVIRONMENT),
    gsSPEndDisplayList(),
};

static const Gfx dl_visual_surface[] = {
    gsDPPipeSync(),
    gsDPSetRenderMode(G_RM_ZB_XLU_DECAL, G_RM_NOOP2),
    gsSPClearGeometryMode(G_LIGHTING),
    gsSPSetGeometryMode(G_ZBUFFER),
    gsSPTexture(0, 0, 0, G_TX_RENDERTILE, G_OFF),
    gsSPEndDisplayList(),
};

static const Gfx dl_debug_box_end[] = {
    gsDPPipeSync(),
    gsDPSetRenderMode(G_RM_OPA_SURF, G_RM_OPA_SURF2),
    gsSPSetGeometryMode(G_LIGHTING | G_CULL_BACK),
    gsSPClearGeometryMode(G_ZBUFFER),
    gsSPTexture(0, 0, 0, G_TX_RENDERTILE, G_OFF),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsDPSetEnvColor(0xFF, 0xFF, 0xFF, 0xFF),
    gsSPEndDisplayList(),
};

u8 viewCycle = 0;

// Puppyprint will call this from elsewhere.
void debug_box_input(void) {
    if (!game_options_debug_active()) {
        viewCycle = hitboxView = surfaceView = 0;
        return;
    }
    if (gPlayer1Controller->buttonPressed & R_JPAD) {
        viewCycle++;
        if (viewCycle > 3) {
            viewCycle = 0;
        }
        hitboxView = viewCycle == 1 || viewCycle == 3;
        surfaceView = viewCycle == 2 || viewCycle == 3;
    }
}

// Count and fill from the same cell in the same order. No simulation runs
// between the two passes, so the surface lists stay fixed during allocation.
static s32 debug_surface_triangles(s32 cellX, s32 cellZ, Vtx *verts) {
    static const struct {
        enum SpatialPartitions partition;
        ColorRGB color;
    } groups[] = {
        { SPATIAL_PARTITION_WALLS, COLOR_RGB_GREEN },
        { SPATIAL_PARTITION_FLOORS, COLOR_RGB_BLUE },
        { SPATIAL_PARTITION_CEILS, COLOR_RGB_RED },
        { SPATIAL_PARTITION_WATER, COLOR_RGB_YELLOW },
    };
    static const ColorRGB warpColor = { 0xFF, 0xA0, 0x00 };
    s32 triangles = 0;
    for (u32 i = 0; i < ARRAY_COUNT(groups) * 2; i++) {
        enum SurfaceQueryStorage storage = (i & 1) ? SURFACE_QUERY_STATIC : SURFACE_QUERY_DYNAMIC;
        struct SurfaceQueryIterator list =
            surface_query_cell(cellX, cellZ, groups[i / 2].partition, storage);
        struct Surface *surf;
        while ((surf = surface_query_next(&list)) != NULL) {
            if (verts != NULL) {
                const u8 *color = SURFACE_IS_INSTANT_WARP(surf->type) ? warpColor : groups[i / 2].color;
                make_vertex(verts, 0, surf->vertex1[0], surf->vertex1[1], surf->vertex1[2], 0, 0,
                            color[0], color[1], color[2], 0x80);
                make_vertex(verts, 1, surf->vertex2[0], surf->vertex2[1], surf->vertex2[2], 0, 0,
                            color[0], color[1], color[2], 0x80);
                make_vertex(verts, 2, surf->vertex3[0], surf->vertex3[1], surf->vertex3[2], 0, 0,
                            color[0], color[1], color[2], 0x80);
                verts += 3;
            }
            triangles++;
        }
    }
    return triangles;
}

static void debug_environment_vertices(Vtx *verts, s32 regions) {
    const TerrainData *p = gEnvironmentRegions + 1;
    for (s32 i = 0; i < regions; i++) {
        // Each region stores its type, opposite X/Z corners and surface height.
        make_vertex(verts, 0, p[1], p[5], p[2], 0, 0, 255, 255, 0, 0x80);
        make_vertex(verts, 1, p[1], p[5], p[4], 0, 0, 255, 255, 0, 0x80);
        make_vertex(verts, 2, p[3], p[5], p[2], 0, 0, 255, 255, 0, 0x80);
        make_vertex(verts, 3, p[3], p[5], p[2], 0, 0, 255, 255, 0, 0x80);
        make_vertex(verts, 4, p[1], p[5], p[4], 0, 0, 255, 255, 0, 0x80);
        make_vertex(verts, 5, p[3], p[5], p[4], 0, 0, 255, 255, 0, 0x80);
        verts += 6;
        p += 6;
    }
}

// Keep each full vertex load a multiple of two triangles. On Fast3D the
// two-triangle macro expands to two commands and the cache has only 16 slots.
#if defined(F3DEX_GBI) || defined(F3DLP_GBI)
#define DEBUG_TRIANGLES_PER_LOAD 10
#define DEBUG_TRIANGLES_PER_COMMAND 2
#else
#define DEBUG_TRIANGLES_PER_LOAD 4
#define DEBUG_TRIANGLES_PER_COMMAND 1
#endif

static s32 debug_surface_commands(s32 triangles) {
    return (triangles + DEBUG_TRIANGLES_PER_LOAD - 1) / DEBUG_TRIANGLES_PER_LOAD
           + (triangles + DEBUG_TRIANGLES_PER_COMMAND - 1) / DEBUG_TRIANGLES_PER_COMMAND;
}

static void visual_surface_display(Gfx **gfx, Vtx *verts, s32 triangles) {
    while (triangles > 0) {
        s32 count = MIN(triangles, DEBUG_TRIANGLES_PER_LOAD);
        gSPVertex((*gfx)++, VIRTUAL_TO_PHYSICAL(verts), count * 3, 0);
        s32 v = 0;
        for (; v + 6 <= count * 3; v += 6) {
            gSP2Triangles((*gfx)++, v, v + 1, v + 2, 0, v + 3, v + 4, v + 5, 0);
        }
        if (count & 1) {
            gSP1Triangle((*gfx)++, v, v + 1, v + 2, 0);
        }
        verts += count * 3;
        triangles -= count;
    }
}

void visual_surface_loop(Gfx **gfx) {
    if (!gSurfaceNodesAllocated || !gSurfacesAllocated || !gMarioState->marioObj) {
        return;
    }
    s32 x = gMarioState->pos[0];
    s32 z = gMarioState->pos[2];
    if (is_outside_level_bounds(x, z)) {
        return;
    }

    s32 cellX = GET_CELL_COORD(x);
    s32 cellZ = GET_CELL_COORD(z);
    s32 surfaces = debug_surface_triangles(cellX, cellZ, NULL);
    s32 regions = gEnvironmentRegions != NULL ? *gEnvironmentRegions : 0;
    s32 triangles = surfaces + 2 * regions;
    if (regions < 0 || triangles == 0) {
        return;
    }

    // The master list uses a local cursor until this layer is complete.
    // Check both ends of the pool before allocating vertices or emitting setup.
    s32 bytes = triangles * 3 * sizeof(Vtx);
    s32 commands = 2 + debug_surface_commands(surfaces);
    if (regions > 0) {
        commands += 2 + debug_surface_commands(2 * regions);
    }
    if (!gfx_pool_has_commands(*gfx, bytes / sizeof(Gfx) + commands + MASTER_END_COMMANDS)) {
        return;
    }
    Vtx *verts = alloc_display_list(bytes);
    if (verts == NULL) {
        return;
    }

    gSPDisplayList((*gfx)++, dl_visual_surface);
    debug_surface_triangles(cellX, cellZ, verts);
    visual_surface_display(gfx, verts, surfaces);
    if (regions > 0) {
        verts += 3 * surfaces;
        debug_environment_vertices(verts, regions);
        gDPPipeSync((*gfx)++);
        gDPSetRenderMode((*gfx)++, G_RM_ZB_XLU_SURF, G_RM_NOOP2);
        visual_surface_display(gfx, verts, 2 * regions);
    }
    gSPDisplayList((*gfx)++, dl_debug_box_end);
}

/**
 * Adds a box to the list to be rendered this frame.
 *
 * If there are already MAX_DEBUG_BOXES boxes, does nothing.
 */
static void append_debug_box(Vec3f center, Vec3f bounds, s16 yaw, s32 type) {
    if (hitboxView) {
        if (sNumBoxes >= MAX_DEBUG_BOXES) {
            return;
        }

        vec3f_to_vec3s(sBoxes[sNumBoxes].center, center);
        vec3f_to_vec3s(sBoxes[sNumBoxes].bounds, bounds);

        sBoxes[sNumBoxes].yaw = yaw;
        sBoxes[sNumBoxes].color = sCurBoxColor;
        sBoxes[sNumBoxes].type = type;
        ++sNumBoxes;
    }
}

/**
 * Draw new boxes with the given color.
 * Color format is 32-bit RGBA.
 * If the alpha component is zero, DBG_BOX_ALPHA (0x7f) will be used instead.
 * Ex: 0xFF000000 becomes 0xFF00007F
 */
void debug_box_color(u32 color) {
    if ((color & 0xFF) == 0) {
        color |= (DBG_BOX_ALPHA);
    }
    sCurBoxColor = color;
}

/**
 * Draws a debug box from (center - bounds) to (center + bounds)
 * To draw a rotated box, use debug_box_rot()
 *
 * @see debug_box_rot()
 */
void debug_box(Vec3f center, Vec3f bounds, s32 type) {
    append_debug_box(center, bounds, 0, type);
}

/**
 * Draws a debug box from (center - bounds) to (center + bounds), rotating it by `yaw`
 */
void debug_box_rot(Vec3f center, Vec3f bounds, s16 yaw, s32 type) {
    append_debug_box(center, bounds, yaw, type);
}

/**
 * Draws a debug box from pMin to pMax
 * To draw a rotated box this way, use debug_box_pos_rot()
 *
 * @see debug_box_pos_rot()
 */
void debug_box_pos(Vec3f pMin, Vec3f pMax, s32 type) {
    debug_box_pos_rot(pMin, pMax, 0x0, type);
}

/**
 * Draws a debug box from pMin to pMax, rotating it in the xz-plane by `yaw`
 */
void debug_box_pos_rot(Vec3f pMin, Vec3f pMax, s16 yaw, s32 type) {
    Vec3f center, bounds;

    bounds[0] = ((pMax[0] - pMin[0]) / 2.0f);
    bounds[1] = ((pMax[1] - pMin[1]) / 2.0f);
    bounds[2] = ((pMax[2] - pMin[2]) / 2.0f);

    vec3f_sum(center, pMin, bounds);

    append_debug_box(center, bounds, yaw, type);
}

static void render_box(Gfx **gfx, int index) {
    struct DebugBox *box = &sBoxes[index];
    s32 color = box->color;
    Mat4 mtxFloat;

    // Allocate the transformation matrix for this box
    Mtx *mtx = alloc_display_list(sizeof(Mtx));

    if (mtx == NULL) {
        return;
    }

    // Calculate rotation matrix
    guRotateF(mtxFloat, ((box->yaw / (f32) 0x10000) * 360.0f), 0, 1.0f, 0);

    // Apply scale to column vectors of matrix
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            mtxFloat[i][j] *= box->bounds[j] * 0.01f;
        }
    }

    // Copy translation into matrix
    for (int i = 0; i < 3; i++) {
        mtxFloat[3][i] = box->center[i];
    }

    // Convert the matrix from floating-point to fixed-point
    mtxf_to_mtx(mtx, mtxFloat);

    // Load the calculated matrix
    gSPMatrix((*gfx)++, mtx, G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_NOPUSH);

    // Set env color to the color of this box
    gDPSetColor((*gfx)++, G_SETENVCOLOR, color);

    if (box->type & DEBUG_SHAPE_BOX) {
        gSPDisplayList((*gfx)++, dl_debug_box_verts);
    }
    if (box->type & DEBUG_SHAPE_CYLINDER) {
        gSPDisplayList((*gfx)++, dl_debug_cylinder_verts);
    }
}

void render_debug_boxes(Gfx **gfx) {
    s32 i;

    debug_box_color(DBG_BOX_DEF_COLOR);

    if (sNumBoxes == 0) {
        return;
    }
    if (gAreaUpdateCounter < 3 || !gfx_pool_has_commands(*gfx, 2 + MASTER_END_COMMANDS)) {
        sNumBoxes = 0;
        return;
    }

    gSPDisplayList((*gfx)++, dl_debug_box_begin);

    for (i = 0; i < sNumBoxes; ++i) {
        // Reserve the matrix, its load, color, each requested shape and the closing list.
        s32 shapes = !!(sBoxes[i].type & DEBUG_SHAPE_BOX) + !!(sBoxes[i].type & DEBUG_SHAPE_CYLINDER);
        if (!gfx_pool_has_commands(*gfx,
                                   sizeof(Mtx) / sizeof(Gfx) + 2 + shapes + 1 + MASTER_END_COMMANDS)) {
            break;
        }
        render_box(gfx, i);
    }

    sNumBoxes = 0;
    gSPDisplayList((*gfx)++, dl_debug_box_end);
}

#endif
