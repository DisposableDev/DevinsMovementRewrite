#include <PR/ultratypes.h>

#include "sm64.h"
#include "level_table.h"
#include "game/collision_profile.h"
#include "game/debug.h"
#include "game/game_init.h"
#include "game/level_update.h"
#include "game/mario.h"
#include "game/object_list_processor.h"
#include "game/object_platform_motion.h"
#include "math_util.h"
#include "surface_collision.h"
#include "surface_load.h"
#include "surface_query.h"
#include "game/puppyprint.h"

/**************************************************
 *                      WALLS                     *
 **************************************************/

static s32 check_wall_vw(f32 d00, f32 d01, f32 d11, f32 d20, f32 d21, f32 mult) {
    f32 v = ((d11 * d20) - (d01 * d21));
    if (v < 0.0f || v > mult) {
        return TRUE;
    }

    f32 w = ((d00 * d21) - (d01 * d20));
    if (w < 0.0f || w > mult || v + w > mult) {
        return TRUE;
    }

    return FALSE;
}

s32 check_wall_edge(Vec3f vert, Vec3f v2, f32 *d00, f32 *d01, f32 *invDenom, f32 *offset,
                    f32 margin_radius) {
    if (FLT_IS_NONZERO(vert[1])) {
        f32 v = (v2[1] / vert[1]);
        if (v < 0.0f || v > 1.0f) {
            return TRUE;
        }

        *d00 = ((vert[0] * v) - v2[0]);
        *d01 = ((vert[2] * v) - v2[2]);
        *invDenom = sqrtf(sqr(*d00) + sqr(*d01));
        *offset = (*invDenom - margin_radius);

        return (*offset > 0.0f);
    }

    return TRUE;
}

// Apply actor-specific pass-through rules to walls, floors and ceilings.
// Mario-only surfaces also stay invisible to camera collision queries.
static ALWAYS_INLINE s32 surface_is_passable_vanish(struct Surface *surface) {
    if (surface->type == SURFACE_MARIO_ONLY_GRIPPY) {
        return o != gMarioObject || (gCollisionFlags & COLLISION_FLAG_CAMERA);
    }
    return surface->type == SURFACE_VANISH_CAP_WALLS && !(gCollisionFlags & COLLISION_FLAG_CAMERA)
           && o != NULL
           && ((o->activeFlags & ACTIVE_FLAG_MOVE_THROUGH_GRATE)
               || (o == gMarioObject && (gMarioState->flags & MARIO_VANISH_CAP)));
}

// The two cursors share one numerical solver; ordinary scans keep their hot loop.
#define WALL_HEIGHT_GROUP_SCAN 0
#include "surface_wall.inc.c"
#if STATIC_WALL_HEIGHT_GROUPS
#undef WALL_HEIGHT_GROUP_SCAN
#define WALL_HEIGHT_GROUP_SCAN 1
#include "surface_wall.inc.c"
#endif
#undef WALL_HEIGHT_GROUP_SCAN

/**
 * Formats the position and wall search for find_wall_collisions.
 */
s32 f32_find_wall_collision(f32 *xPtr, f32 *yPtr, f32 *zPtr, f32 offsetY, f32 radius) {
    struct WallCollisionData collision;

    collision.offsetY = offsetY;
    collision.radius = radius;

    collision.x = *xPtr;
    collision.y = *yPtr;
    collision.z = *zPtr;

    collision.numWalls = 0;

    s32 numCollisions = find_wall_collisions(&collision);

    *xPtr = collision.x;
    *yPtr = collision.y;
    *zPtr = collision.z;

    return numCollisions;
}

/**
 * Find wall collisions and receive their push.
 */
static s32 find_wall_collisions_in_cells(struct WallCollisionData *colData, s32 minCellX, s32 maxCellX,
                                         s32 minCellZ, s32 maxCellZ) {
    s32 numCollisions = 0;

    for (s32 cellX = minCellX; cellX <= maxCellX; cellX++) {
        for (s32 cellZ = minCellZ; cellZ <= maxCellZ; cellZ++) {
            if (!(gCollisionFlags & COLLISION_FLAG_EXCLUDE_DYNAMIC)
                && !surface_query_cell_is_empty(cellX, cellZ, SPATIAL_PARTITION_WALLS,
                                                SURFACE_QUERY_DYNAMIC)) {
                // Check for surfaces belonging to objects.
                numCollisions += find_wall_collisions_from_list(
                    surface_query_cell(cellX, cellZ, SPATIAL_PARTITION_WALLS, SURFACE_QUERY_DYNAMIC),
                    colData, NULL, NULL);
            }

            // Check for surfaces that are a part of level geometry.
            numCollisions += find_wall_collisions_from_list(
                surface_query_cell(cellX, cellZ, SPATIAL_PARTITION_WALLS, SURFACE_QUERY_STATIC),
                colData, NULL, NULL);
        }
    }
    return numCollisions;
}

#if STATIC_WALL_HEIGHT_GROUPS
static __attribute__((noinline)) s32 find_wall_collisions_in_cells_with_height_groups(
    struct WallCollisionData *colData, s32 minCellX, s32 maxCellX, s32 minCellZ, s32 maxCellZ) {
    s32 numCollisions = 0;

    for (s32 cellX = minCellX; cellX <= maxCellX; cellX++) {
        for (s32 cellZ = minCellZ; cellZ <= maxCellZ; cellZ++) {
            if (!(gCollisionFlags & COLLISION_FLAG_EXCLUDE_DYNAMIC)
                && !surface_query_cell_is_empty(cellX, cellZ, SPATIAL_PARTITION_WALLS,
                                                SURFACE_QUERY_DYNAMIC)) {
                // Check for surfaces belonging to objects.
                numCollisions += find_wall_collisions_from_list(
                    surface_query_cell(cellX, cellZ, SPATIAL_PARTITION_WALLS, SURFACE_QUERY_DYNAMIC),
                    colData, NULL, NULL);
            }

            struct SurfaceQueryIterator walls =
                surface_query_cell(cellX, cellZ, SPATIAL_PARTITION_WALLS, SURFACE_QUERY_STATIC);
#if STATIC_WALL_HEIGHT_GROUPS
            s32 groupCount;
            const struct StaticWallHeightGroup *groups =
                static_wall_height_groups(cellX, cellZ, colData->y + colData->offsetY, &groupCount);
            if (groups != NULL) {
                numCollisions += find_wall_collisions_from_height_groups(walls, colData, NULL, NULL,
                                                                         groups, groupCount);
                continue;
            }
#endif
            numCollisions += find_wall_collisions_from_list(walls, colData, NULL, NULL);
        }
    }
    return numCollisions;
}

#if STATIC_SURFACE_INDEX
// Keep the normal and grouped loops separate. Wall pushes never change the probe height.
static __attribute__((noinline)) s32 find_wall_collisions_in_cells_by_band(
    struct WallCollisionData *colData, s32 minCellX, s32 maxCellX, s32 minCellZ, s32 maxCellZ) {
    s32 numCollisions = 0;

    for (s32 cellX = minCellX; cellX <= maxCellX; cellX++) {
        for (s32 cellZ = minCellZ; cellZ <= maxCellZ; cellZ++) {
            if (!(gCollisionFlags & COLLISION_FLAG_EXCLUDE_DYNAMIC)
                && !surface_query_cell_is_empty(cellX, cellZ, SPATIAL_PARTITION_WALLS,
                                                SURFACE_QUERY_DYNAMIC)) {
                // Check for surfaces belonging to objects.
                numCollisions += find_wall_collisions_from_list(
                    surface_query_cell(cellX, cellZ, SPATIAL_PARTITION_WALLS, SURFACE_QUERY_DYNAMIC),
                    colData, NULL, NULL);
            }

            u32 row = gWallBands->id[cellZ * NUM_CELLS + cellX];
            // Integer wall limits make truncation conservative even just below zero.
            u32 band = ((u32) (s32) (colData->y + colData->offsetY) + STATIC_WALL_BAND_LIMIT)
                       >> STATIC_WALL_BAND_SHIFT;
            struct SurfaceQueryIterator walls;
            if (row && band < STATIC_WALL_BAND_COUNT) {
                const u16 *span = &gWallBands->offset[row - 1][band];
                if (span[0] == span[1]) {
                    continue;
                }
                walls = surface_query_list(NULL);
                walls.next.surfaces = gWallBands->refs + span[0];
                walls.remaining = span[1] - span[0];
            } else {
                walls = surface_query_cell(cellX, cellZ, SPATIAL_PARTITION_WALLS, SURFACE_QUERY_STATIC);
            }
            numCollisions += find_wall_collisions_from_list(walls, colData, NULL, NULL);
        }
    }
    return numCollisions;
}

#endif
#endif

// An absent or invalidated index must retain the original cell-scan loop.
// Keep grouped bookkeeping in a separate call so it cannot widen that hot loop.
static ALWAYS_INLINE s32 dispatch_wall_collisions_in_cells(struct WallCollisionData *colData,
                                                           s32 minCellX, s32 maxCellX, s32 minCellZ,
                                                           s32 maxCellZ) {
#if STATIC_WALL_HEIGHT_GROUPS
#if STATIC_SURFACE_INDEX
    if (gWallBands != NULL && gStaticSurfaceIndex.offsets != NULL
        && gStaticSurfaceIndex.generation == gStaticSurfaceGeneration) {
        return find_wall_collisions_in_cells_by_band(colData, minCellX, maxCellX, minCellZ, maxCellZ);
    }
#endif
    if (gStaticWallHeightIndex.cells != NULL
        && gStaticWallHeightIndex.generation == gStaticSurfaceGeneration) {
        return find_wall_collisions_in_cells_with_height_groups(colData, minCellX, maxCellX, minCellZ,
                                                                maxCellZ);
    }
#endif
    return find_wall_collisions_in_cells(colData, minCellX, maxCellX, minCellZ, maxCellZ);
}

// A certificate bounds every static wall in a cell. It is valid only for
// the generation that supplied those wall faces.
static s32 coin_wall_probe_is_clear(struct WallCollisionData *data, s32 cellX, s32 cellZ) {
    static struct {
        u32 generation;
        s32 cell;
        s16 minX, maxX, minY, maxY, minZ, maxZ;
        u8 valid;
    } bounds[16];
    if (!surface_query_cell_is_empty(cellX, cellZ, SPATIAL_PARTITION_WALLS, SURFACE_QUERY_DYNAMIC)) {
        return FALSE;
    }
    s32 cell = cellZ * NUM_CELLS + cellX;
    u32 slot = (cellX ^ (cellZ * 5u)) & 15;
    if (!bounds[slot].valid || bounds[slot].generation != gStaticSurfaceGeneration
        || bounds[slot].cell != cell) {
        struct SurfaceQueryIterator walls =
            surface_query_cell(cellX, cellZ, SPATIAL_PARTITION_WALLS, SURFACE_QUERY_STATIC);
        bounds[slot].minX = bounds[slot].minY = bounds[slot].minZ = 32767;
        bounds[slot].maxX = bounds[slot].maxY = bounds[slot].maxZ = -32768;
        for (struct Surface *wall = surface_query_next(&walls); wall != NULL;
             wall = surface_query_next(&walls)) {
            bounds[slot].minX =
                MIN(bounds[slot].minX, MIN(wall->vertex1[0], MIN(wall->vertex2[0], wall->vertex3[0])));
            bounds[slot].maxX =
                MAX(bounds[slot].maxX, MAX(wall->vertex1[0], MAX(wall->vertex2[0], wall->vertex3[0])));
            bounds[slot].minZ =
                MIN(bounds[slot].minZ, MIN(wall->vertex1[2], MIN(wall->vertex2[2], wall->vertex3[2])));
            bounds[slot].maxZ =
                MAX(bounds[slot].maxZ, MAX(wall->vertex1[2], MAX(wall->vertex2[2], wall->vertex3[2])));
            bounds[slot].minY = MIN(bounds[slot].minY, wall->lowerY);
            bounds[slot].maxY = MAX(bounds[slot].maxY, wall->upperY);
        }
        bounds[slot].generation = gStaticSurfaceGeneration;
        bounds[slot].cell = cell;
        bounds[slot].valid = TRUE;
    }

    // With all walls outside their native initial reach, the first push is
    // impossible, so no wall can expand the margin or change the probe.
    f32 y = data->y + data->offsetY;
    f32 reach = data->radius + 1.0f;
    return y < bounds[slot].minY || y > bounds[slot].maxY || data->x < bounds[slot].minX - reach
           || data->x > bounds[slot].maxX + reach || data->z < bounds[slot].minZ - reach
           || data->z > bounds[slot].maxZ + reach;
}

static s32 find_wall_collisions_internal(struct WallCollisionData *colData, s32 coinProbe) {
    s32 numCollisions = 0;
    s32 x = colData->x;
    s32 z = colData->z;
    PUPPYPRINT_ADD_COUNTER(gPuppyCallCounter.collision_wall);
    PUPPYPRINT_GET_COLLISION_SNAPSHOT();

    colData->numWalls = 0;
    if (gCurrLevelNum == LEVEL_BOWSER_3 && !gCollisionFlags && colData->radius >= 0.0f
        && colData->radius <= 150.0f && colData->y + colData->offsetY >= 307.0f) {
        u32 ix = ((u32) x + 2560) >> 7, iz = ((u32) z + 2560) >> 7;
        // The same cell clearance excludes the falling platforms and static walls.
        if (ix < 40 && iz < 40 && colData->radius < gBowserArenaEdgeClearance[iz][ix] * 8) {
            profiler_collision_update(first);
            return 0;
        }
    }

    if (is_outside_level_bounds(x, z)) {
        profiler_collision_update(first);
        return numCollisions;
    }

    // World (level) consists of a 16x16 grid. Find where the collision is on the grid (round toward
    // -inf)
    s32 minCellX = GET_CELL_COORD(x - colData->radius);
    s32 minCellZ = GET_CELL_COORD(z - colData->radius);
    s32 maxCellX = GET_CELL_COORD(x + colData->radius);
    s32 maxCellZ = GET_CELL_COORD(z + colData->radius);

    s32 scan = minCellX != maxCellX || minCellZ != maxCellZ;
    if (!scan) {
        scan = !surface_query_cell_is_empty(minCellX, minCellZ, SPATIAL_PARTITION_WALLS,
                                            SURFACE_QUERY_STATIC)
               || (!(gCollisionFlags & COLLISION_FLAG_EXCLUDE_DYNAMIC)
                   && !surface_query_cell_is_empty(minCellX, minCellZ, SPATIAL_PARTITION_WALLS,
                                                   SURFACE_QUERY_DYNAMIC));
        if (scan && coinProbe && colData->radius >= 0.0f && colData->radius <= 150.0f) {
            scan = !coin_wall_probe_is_clear(colData, minCellX, minCellZ);
        }
    }
    if (scan) {
        numCollisions =
            dispatch_wall_collisions_in_cells(colData, minCellX, maxCellX, minCellZ, maxCellZ);
    }

    gCollisionFlags &= ~(COLLISION_FLAG_RETURN_FIRST | COLLISION_FLAG_EXCLUDE_DYNAMIC
                         | COLLISION_FLAG_INCLUDE_INTANGIBLE);
#ifdef VANILLA_DEBUG
    // Increment the debug tracker.
    gNumCalls.wall++;
#endif

    profiler_collision_update(first);
    return numCollisions;
}

s32 find_wall_collisions(struct WallCollisionData *colData) {
    return find_wall_collisions_internal(colData, FALSE);
}

s32 find_coin_wall_collisions(struct WallCollisionData *colData) {
    return find_wall_collisions_internal(colData, TRUE);
}

// Mario can reuse height-filtered wall lists over several movement substeps.
// Caller-owned lists already have their own conservative height bounds.
static s32 find_wall_collisions_with_cache(struct WallCollisionData *colData,
                                           struct WallCollisionCache *cache) {
    s32 numCollisions = 0;
    s32 leftCache = FALSE;
    s32 x = colData->x;
    s32 z = colData->z;
    f32 originalX = colData->x;
    f32 originalZ = colData->z;
    s32 minCellX, minCellZ, maxCellX, maxCellZ;
    f32 queryY = colData->y + colData->offsetY;
    if (is_outside_level_bounds(x, z) || queryY < cache->minY || queryY > cache->maxY
        || colData->radius > cache->maxRadius || colData->x < cache->minX || colData->x > cache->maxX
        || colData->z < cache->minZ || colData->z > cache->maxZ) {
        return find_wall_collisions(colData);
    }

    minCellX = GET_CELL_COORD(x - colData->radius);
    minCellZ = GET_CELL_COORD(z - colData->radius);
    maxCellX = GET_CELL_COORD(x + colData->radius);
    maxCellZ = GET_CELL_COORD(z + colData->radius);
    // This is also checked by Mario, but keep the engine entry point safe if a
    // wall push moves the next probe beyond the cached cells.
    if (minCellX < cache->minCellX || maxCellX >= cache->minCellX + cache->cellCountX
        || minCellZ < cache->minCellZ || maxCellZ >= cache->minCellZ + cache->cellCountZ) {
        return find_wall_collisions(colData);
    }

    PUPPYPRINT_ADD_COUNTER(gPuppyCallCounter.collision_wall);
    PUPPYPRINT_GET_COLLISION_SNAPSHOT();
    colData->numWalls = 0;

    for (s32 cellX = minCellX; cellX <= maxCellX; cellX++) {
        for (s32 cellZ = minCellZ; cellZ <= maxCellZ; cellZ++) {
            struct WallCollisionCacheCell *cell =
                &cache
                     ->cells[(cellX - cache->minCellX) * cache->cellCountZ + (cellZ - cache->minCellZ)];
            if (!(gCollisionFlags & COLLISION_FLAG_EXCLUDE_DYNAMIC)) {
                numCollisions += find_wall_collisions_from_list(surface_query_list(cell->dynamicWalls),
                                                                colData, cache, &leftCache);
                if (leftCache) {
                    break;
                }
            }
            numCollisions += find_wall_collisions_from_list(surface_query_list(cell->staticWalls),
                                                            colData, cache, &leftCache);
            if (leftCache) {
                break;
            }
        }
        if (leftCache) {
            break;
        }
    }

    if (leftCache) {
        // The filtered lists omitted walls outside the region. Redo this
        // query from its original position and in the original wall order.
        colData->x = originalX;
        colData->z = originalZ;
        colData->numWalls = 0;
        numCollisions =
            dispatch_wall_collisions_in_cells(colData, minCellX, maxCellX, minCellZ, maxCellZ);
    }

    gCollisionFlags &= ~(COLLISION_FLAG_RETURN_FIRST | COLLISION_FLAG_EXCLUDE_DYNAMIC
                         | COLLISION_FLAG_INCLUDE_INTANGIBLE);
#ifdef VANILLA_DEBUG
    gNumCalls.wall++;
#endif
    profiler_collision_update(first);
    return numCollisions;
}

/**
 * Collides with walls and returns the most recent wall.
 */
void resolve_and_return_wall_collisions(Vec3f pos, f32 offset, f32 radius,
                                        struct WallCollisionData *collisionData) {
    collisionData->x = pos[0];
    collisionData->y = pos[1];
    collisionData->z = pos[2];
    collisionData->radius = radius;
    collisionData->offsetY = offset;

    find_wall_collisions(collisionData);

    pos[0] = collisionData->x;
    pos[1] = collisionData->y;
    pos[2] = collisionData->z;
}

void resolve_and_return_wall_collisions_cached(Vec3f pos, f32 offset, f32 radius,
                                               struct WallCollisionData *collisionData,
                                               struct WallCollisionCache *cache) {
    collisionData->x = pos[0];
    collisionData->y = pos[1];
    collisionData->z = pos[2];
    collisionData->radius = radius;
    collisionData->offsetY = offset;

    find_wall_collisions_with_cache(collisionData, cache);

    pos[0] = collisionData->x;
    pos[1] = collisionData->y;
    pos[2] = collisionData->z;
}

/**************************************************
 *                     CEILINGS                   *
 **************************************************/

void add_ceil_margin(s32 *x, s32 *z, Vec3s target1, Vec3s target2, f32 margin) {
    register f32 diff_x = target1[0] - *x + target2[0] - *x;
    register f32 diff_z = target1[2] - *z + target2[2] - *z;
    register f32 invDenom = margin / sqrtf(sqr(diff_x) + sqr(diff_z));

    *x += diff_x * invDenom;
    *z += diff_z * invDenom;
}

static s32 check_within_ceil_triangle_bounds(s32 x, s32 z, struct Surface *surf, f32 margin) {
    s32 addMargin = surf->type != SURFACE_HANGABLE && !FLT_IS_NONZERO(margin);
    Vec3i vx, vz;
    vx[0] = surf->vertex1[0];
    vz[0] = surf->vertex1[2];
    if (addMargin) {
        add_ceil_margin(&vx[0], &vz[0], surf->vertex2, surf->vertex3, margin);
    }

    vx[1] = surf->vertex2[0];
    vz[1] = surf->vertex2[2];
    if (addMargin) {
        add_ceil_margin(&vx[1], &vz[1], surf->vertex3, surf->vertex1, margin);
    }

    // Checking if point is in bounds of the triangle laterally.
    if (((vz[0] - z) * (vx[1] - vx[0]) - (vx[0] - x) * (vz[1] - vz[0])) > 0) {
        return FALSE;
    }

    // Slight optimization by checking these later.
    vx[2] = surf->vertex3[0];
    vz[2] = surf->vertex3[2];
    if (addMargin) {
        add_ceil_margin(&vx[2], &vz[2], surf->vertex1, surf->vertex2, margin);
    }

    if (((vz[1] - z) * (vx[2] - vx[1]) - (vx[1] - x) * (vz[2] - vz[1])) > 0) {
        return FALSE;
    }
    if (((vz[2] - z) * (vx[0] - vx[2]) - (vx[2] - x) * (vz[0] - vz[2])) > 0) {
        return FALSE;
    }

    return TRUE;
}

/**
 * Iterate through the list of ceilings and find the first ceiling over a given point.
 */
static struct Surface *find_ceil_from_list(struct SurfaceQueryIterator candidates, s32 x, s32 y, s32 z,
                                           f32 *pheight) {
    const f32 triangleMargin = 1.5f;
    register struct Surface *surf, *ceil = NULL;
    register f32 height;
    SurfaceType type = SURFACE_DEFAULT;
    *pheight = CELL_HEIGHT_LIMIT;
    // Stay in this loop until out of ceilings.
    while ((surf = surface_query_next(&candidates)) != NULL) {
#if COLLISION_PROFILING
        COLLISION_PROFILE_COUNT(COLLISION_PROFILE_CEIL_NODES);
#endif
        type = surf->type;

        // Sloped grates can be classified as ceilings instead of walls.
        if (surface_is_passable_vanish(surf)) {
            continue;
        }

        // Exclude all ceilings below the point
        if (y > surf->upperY) {
            continue;
        }

        // Determine if checking for the camera or not
        if (gCollisionFlags & COLLISION_FLAG_CAMERA) {
            if (surf->flags & SURFACE_FLAG_NO_CAM_COLLISION) {
                continue;
            }
        } else if (type == SURFACE_CAMERA_BOUNDARY) {
            // Ignore camera only surfaces
            continue;
        }

        // Check that the point is within the triangle bounds
        if (!check_within_ceil_triangle_bounds(x, z, surf, triangleMargin)) {
            continue;
        }

        // Find the height of the ceil at the given location
        height = get_surface_height_at_location(x, z, surf);

        // Exclude ceilings above the previous lowest ceiling
        if (height > *pheight) {
            continue;
        }

        // Checks for ceiling interaction
        if (y > height) {
            continue;
        }

        // Use the current ceiling
        *pheight = height;
        ceil = surf;

        // Exit the loop if it's not possible for another ceiling to be closer
        // to the original point, or if COLLISION_FLAG_RETURN_FIRST.
        if (height == y || (gCollisionFlags & COLLISION_FLAG_RETURN_FIRST)) {
            break;
        }
    }
    return ceil;
}

/**
 * Find the lowest ceiling above a given position and return the height.
 */
f32 find_ceil(f32 posX, f32 posY, f32 posZ, struct Surface **pceil) {
    f32 height = CELL_HEIGHT_LIMIT;
    f32 dynamicHeight = CELL_HEIGHT_LIMIT;
    PUPPYPRINT_ADD_COUNTER(gPuppyCallCounter.collision_ceil);
    PUPPYPRINT_GET_COLLISION_SNAPSHOT();
    s32 x = posX;
    s32 y = posY;
    s32 z = posZ;
    *pceil = NULL;

    if (is_outside_level_bounds(x, z)) {
        profiler_collision_update(first);
        return height;
    }

    // Each level is split into cells to limit load, find the appropriate cell.
    s32 cellX = GET_CELL_COORD(x);
    s32 cellZ = GET_CELL_COORD(z);

    struct SurfaceQueryIterator surfaceList;
    struct Surface *ceil = NULL;
    struct Surface *dynamicCeil = NULL;

    s32 includeDynamic = !(gCollisionFlags & COLLISION_FLAG_EXCLUDE_DYNAMIC);

    if (includeDynamic) {
        // Check for surfaces belonging to objects.
        surfaceList = surface_query_cell(cellX, cellZ, SPATIAL_PARTITION_CEILS, SURFACE_QUERY_DYNAMIC);
        dynamicCeil = find_ceil_from_list(surfaceList, x, y, z, &dynamicHeight);

        // Static ceilings above the dynamic candidate cannot win.
        height = dynamicHeight;
    }

    // Check for surfaces that are a part of level geometry.
    surfaceList = surface_query_cell(cellX, cellZ, SPATIAL_PARTITION_CEILS, SURFACE_QUERY_STATIC);
    ceil = find_ceil_from_list(surfaceList, x, y, z, &height);

    // Use the lower ceiling, retaining dynamic ownership at equal heights.
    if (includeDynamic && height >= dynamicHeight) {
        ceil = dynamicCeil;
        height = dynamicHeight;
    }

    // To prevent accidentally leaving the floor tangible, stop checking for it.
    gCollisionFlags &= ~(COLLISION_FLAG_RETURN_FIRST | COLLISION_FLAG_EXCLUDE_DYNAMIC
                         | COLLISION_FLAG_INCLUDE_INTANGIBLE);

    // Return the ceiling.
    *pceil = ceil;
#ifdef VANILLA_DEBUG
    // Increment the debug tracker.
    gNumCalls.ceil++;
#endif

    profiler_collision_update(first);
    return height;
}

/**************************************************
 *                     FLOORS                     *
 **************************************************/

static s32 check_within_floor_triangle_bounds(s32 x, s32 z, struct Surface *surf) {
    Vec3i vx, vz;
    vx[0] = surf->vertex1[0];
    vz[0] = surf->vertex1[2];
    vx[1] = surf->vertex2[0];
    vz[1] = surf->vertex2[2];

    if (((vz[0] - z) * (vx[1] - vx[0]) - (vx[0] - x) * (vz[1] - vz[0])) < 0) {
        return FALSE;
    }

    vx[2] = surf->vertex3[0];
    vz[2] = surf->vertex3[2];

    if (((vz[1] - z) * (vx[2] - vx[1]) - (vx[1] - x) * (vz[2] - vz[1])) < 0) {
        return FALSE;
    }
    if (((vz[2] - z) * (vx[0] - vx[2]) - (vx[2] - x) * (vz[0] - vz[2])) < 0) {
        return FALSE;
    }
    return TRUE;
}

// Round upward once per selected floor, keeping the sorted-list cutoff integral.
// Extreme seeds conservatively retain candidates without an out-of-range cast.
static ALWAYS_INLINE s32 floor_height_cutoff(f32 height) {
    if (!(height > -2147483648.0f)) {
        return (-2147483647 - 1);
    }
    if (height >= 2147483648.0f) {
        return 2147483647;
    }
    s32 cutoff = (s32) height;
    if ((f32) cutoff < height) {
        cutoff++;
    }
    return cutoff;
}

/**
 * Find the highest eligible floor under a given point.
 */
static struct Surface *find_floor_from_list(struct SurfaceQueryIterator candidates, s32 x, s32 y, s32 z,
                                            f32 *pheight) {
    register struct Surface *surf, *floor = NULL;
    register SurfaceType type = SURFACE_DEFAULT;
    register f32 height;
    register s32 bufferY = y + FIND_FLOOR_BUFFER;
    s32 minimumUpperY = floor_height_cutoff(*pheight);

    // Iterate through the list of floors until there are no more floors.
    while ((surf = surface_query_next(&candidates)) != NULL) {
#if COLLISION_PROFILING
        COLLISION_PROFILE_COUNT(COLLISION_PROFILE_FLOOR_NODES);
#endif
        // Reject floors above the query before loading their other fields.
        if (bufferY < surf->lowerY) {
            continue;
        }
        // Floors are sorted by upperY. No later floor can beat the height
        // already found, including a floor found in the dynamic partition.
        if (surf->upperY < minimumUpperY) {
            break;
        }
        type = surf->type;

        if (surface_is_passable_vanish(surf)) {
            continue;
        }

        // To prevent the Merry-Go-Round room from loading when Mario passes above the hole that leads
        // there, SURFACE_INTANGIBLE is used. This prevent the wrong room from loading, but can also
        // allow Mario to pass through.
        if (!(gCollisionFlags & COLLISION_FLAG_INCLUDE_INTANGIBLE) && (type == SURFACE_INTANGIBLE)) {
            continue;
        }

        // Determine if we are checking for the camera or not.
        if (gCollisionFlags & COLLISION_FLAG_CAMERA) {
            if (surf->flags & SURFACE_FLAG_NO_CAM_COLLISION) {
                continue;
            }
        } else if (type == SURFACE_CAMERA_BOUNDARY) {
            continue; // If we are not checking for the camera, ignore camera only floors.
        }

        // Check that the point is within the triangle bounds.
        if (!check_within_floor_triangle_bounds(x, z, surf)) {
            continue;
        }

        // Get the height of the floor under the current location.
        height = (surf->flags & SURFACE_FLAG_FIXED_HEIGHT) ? -surf->originOffset
                                                           : get_surface_height_at_location(x, z, surf);

        // Exclude floors lower than the previous highest floor.
        if (height <= *pheight) {
            continue;
        }

        // Checks for floor interaction with a FIND_FLOOR_BUFFER unit buffer.
        if (bufferY < height) {
            continue;
        }

        // Use the current floor
        *pheight = height;
        floor = surf;
        minimumUpperY = floor_height_cutoff(height);

        // Exit the loop if it's not possible for another floor to be closer
        // to the original point, or if COLLISION_FLAG_RETURN_FIRST.
        if ((height == bufferY) || (gCollisionFlags & COLLISION_FLAG_RETURN_FIRST)) {
            break;
        }
    }
    return floor;
}

#if COLLISION_RESULT_CACHES
#define STATIC_FLOOR_CACHE_SIZE 8

struct StaticFloorCacheEntry {
    s32 x, y, z;
    u32 frame, generation;
    const void *list;
    struct Surface *floor;
    f32 minimumHeight, height;
    s32 ignoreGrates;
};

static struct StaticFloorCacheEntry sStaticFloorCache[STATIC_FLOOR_CACHE_SIZE];
#endif

// Match strict interiors of the eight flat star triangles. Edges retain native list order.
static struct Surface *bowser_arena_static_floor(struct SurfaceQueryIterator list, s32 x, s32 z) {
    static u32 generation;
    static struct Surface *refs[8];
    static const s16 vertices[8][6] = {
        { -2364, -787, -1182, 394, -787, -1024 }, { -1182, 394, -1497, 2050, 0, 1262 },
        { -787, -1024, -1182, 394, 0, 1262 },     { 788, -1024, 0, -2522, -787, -1024 },
        { -787, -1024, 0, 1262, 1183, 394 },      { -787, -1024, 1183, 394, 788, -1024 },
        { 0, 1262, 1498, 2050, 1183, 394 },       { 1183, 394, 2365, -787, 788, -1024 }
    };
    u32 ix = ((u32) x + 2560) >> 7, iz = ((u32) z + 2560) >> 7;
    if (ix >= 40 || iz >= 40) {
        return NULL;
    }
    static const s32 eq[8][3][3] = {
        { { 1181, -1182, 1861650 }, { -1418, -395, -1520446 }, { 237, 1577, 1801367 } },
        { { 1656, 315, 1833282 }, { -788, -1497, 1889214 }, { -868, 1182, -1491684 } },
        { { 1418, 395, 1520446 }, { 868, -1182, 1491684 }, { -2286, 787, -993194 } },
        { { -1498, 788, 1987336 }, { 1498, 787, 1984814 }, { 0, -1575, -1612800 } },
        { { 2286, -787, 993194 }, { -868, -1183, 1492946 }, { -1418, 1970, 901314 } },
        { { 1418, -1970, -901314 }, { -1418, 395, 1521864 }, { 0, 1575, 1612800 } },
        { { 788, -1498, 1890476 }, { -1656, 315, 1834938 }, { 868, 1183, -1492946 } },
        { { -1181, -1182, 1862831 }, { -237, 1577, 1801604 }, { 1418, -395, -1521864 } }
    };
    s32 id = -1;
    for (s32 i = 0; i < 8; i++) {
        s32 k = 0;
        for (; k < 3; k++) {
            if (x * eq[i][k][0] + z * eq[i][k][1] + eq[i][k][2] <= 0) {
                break;
            }
        }
        if (k == 3) {
            id = i;
            break;
        }
    }
    if (id < 0) {
        return NULL;
    }
    if (generation != gStaticSurfaceGeneration) {
        generation = gStaticSurfaceGeneration;
        for (s32 i = 0; i < 8; i++) {
            refs[i] = NULL;
        }
    }
    if (refs[id]) {
        return refs[id];
    }
    struct Surface *s;
    const s16 *v = vertices[id];
    while ((s = surface_query_next(&list)) != NULL) {
        if (s->type == SURFACE_DEFAULT && s->normal.y == 1.0f && s->originOffset == -307.0f
            && s->vertex1[0] == v[0] && s->vertex1[2] == v[1] && s->vertex2[0] == v[2]
            && s->vertex2[2] == v[3] && s->vertex3[0] == v[4] && s->vertex3[2] == v[5]) {
            refs[id] = s;
            return s;
        }
    }
    return NULL;
}

static struct Surface *find_static_floor_from_list(struct SurfaceQueryIterator candidates, s32 x, s32 y,
                                                   s32 z, f32 *height) {
    if (gCurrLevelNum == LEVEL_BOWSER_3 && !gCollisionFlags && y + FIND_FLOOR_BUFFER >= 307) {
        struct Surface *arenaFloor = bowser_arena_static_floor(candidates, x, z);
        if (arenaFloor != NULL) {
            if (*height >= 307.0f) {
                return NULL;
            }
            *height = 307.0f;
            return arenaFloor;
        }
    }
    if (gCollisionFlags == 0 && !surface_query_has_multiple(candidates)) {
        struct SurfaceQueryIterator single = candidates;
        struct Surface *surface = surface_query_next(&single);
        if (surface == NULL) {
            return NULL;
        }
        if (surface->type == SURFACE_DEFAULT && (surface->flags & SURFACE_FLAG_FIXED_HEIGHT)) {
#if COLLISION_PROFILING
            COLLISION_PROFILE_COUNT(COLLISION_PROFILE_FLOOR_NODES);
#endif
            f32 flatHeight = -surface->originOffset;
            s32 bufferY = y + FIND_FLOOR_BUFFER;
            if (flatHeight > *height && flatHeight <= bufferY && surface->lowerY <= bufferY
                && check_within_floor_triangle_bounds(x, z, surface)) {
                *height = flatHeight;
                return surface;
            }
            return NULL;
        }
    }
#if COLLISION_RESULT_CACHES
    // Short lists already cost little. Special queries retain their native
    // ordering and one-shot flag behavior, without populating this cache.
    if (!surface_query_has_multiple(candidates) || gCollisionFlags != 0) {
        return find_floor_from_list(candidates, x, y, z, height);
    }

    const void *list = surface_query_identity(candidates);
    s32 ignoreGrates = o != NULL
                       && ((o->activeFlags & ACTIVE_FLAG_MOVE_THROUGH_GRATE)
                           || (o == gMarioObject && (gMarioState->flags & MARIO_VANISH_CAP)));
    ignoreGrates |= (o == gMarioObject) << 1;
    // Fold higher coordinate bits into the slot: aligned placements should
    // not repeatedly evict each other merely because their low bits match.
    u32 hash = (u32) x ^ ((u32) z << 1) ^ ((u32) y << 2);
    hash ^= hash >> 7;
    hash ^= hash >> 3;
    u32 slot = hash & (STATIC_FLOOR_CACHE_SIZE - 1);
    struct StaticFloorCacheEntry *entry = &sStaticFloorCache[slot];

    // Dynamic floors are still searched every time. Their winning height is
    // part of the key because it changes how the static list is searched.
    // Terrain loads and late static object publication advance the generation.
    if (entry->list == list && entry->frame == gGlobalTimer
        && entry->generation == gStaticSurfaceGeneration && entry->x == x && entry->y == y
        && entry->z == z && entry->minimumHeight == *height && entry->ignoreGrates == ignoreGrates) {
        *height = entry->height;
        return entry->floor;
    }

    entry->minimumHeight = *height;
    entry->floor = find_floor_from_list(candidates, x, y, z, height);
    entry->height = *height;
    entry->list = list;
    entry->frame = gGlobalTimer;
    entry->generation = gStaticSurfaceGeneration;
    entry->x = x;
    entry->y = y;
    entry->z = z;
    entry->ignoreGrates = ignoreGrates;
    return entry->floor;
#else
    return find_floor_from_list(candidates, x, y, z, height);
#endif
}

// Generic triangle bounds func
ALWAYS_INLINE static s32 check_within_bounds_y_norm(s32 x, s32 z, struct Surface *surf) {
    if (surf->normal.y >= NORMAL_FLOOR_THRESHOLD) {
        return check_within_floor_triangle_bounds(x, z, surf);
    }
    return check_within_ceil_triangle_bounds(x, z, surf, 0);
}

/**
 * Iterate through the list of water floors and find the first water floor under a given point.
 */
static struct Surface *find_water_floor_from_list(struct SurfaceQueryIterator candidates, s32 x, s32 y,
                                                  s32 z, f32 *pheight) {
    register struct Surface *surf;
    struct Surface *floor = NULL;
    struct SurfaceQueryIterator tops = candidates;
    struct SurfaceQueryIterator bottoms = candidates;
    f32 height = FLOOR_LOWER_LIMIT;
    f32 curHeight = FLOOR_LOWER_LIMIT;
    f32 bottomHeight = FLOOR_LOWER_LIMIT;
    f32 curBottomHeight = FLOOR_LOWER_LIMIT;
    f32 buffer = FIND_FLOOR_BUFFER;

    // Iterate through the list of water floors until there are no more water floors.
    // SURFACE_NEW_WATER_BOTTOM
    while ((surf = surface_query_next(&bottoms)) != NULL) {
#if COLLISION_PROFILING
        COLLISION_PROFILE_COUNT(COLLISION_PROFILE_WATER_NODES);
#endif

        // skip wall angled water
        if (surf->type != SURFACE_NEW_WATER_BOTTOM || absf(surf->normal.y) < NORMAL_FLOOR_THRESHOLD) {
            continue;
        }

        if (!check_within_bounds_y_norm(x, z, surf)) {
            continue;
        }

        curBottomHeight = get_surface_height_at_location(x, z, surf);

        if (curBottomHeight < y + buffer) {
            continue;
        } else {
            bottomHeight = curBottomHeight;
        }
    }

    // Iterate through the list of water tops until there are no more water tops.
    // SURFACE_NEW_WATER
    while ((surf = surface_query_next(&tops)) != NULL) {
#if COLLISION_PROFILING
        COLLISION_PROFILE_COUNT(COLLISION_PROFILE_WATER_NODES);
#endif

        // skip water tops or wall angled water bottoms
        if (surf->type == SURFACE_NEW_WATER_BOTTOM || absf(surf->normal.y) < NORMAL_FLOOR_THRESHOLD) {
            continue;
        }

        if (!check_within_bounds_y_norm(x, z, surf)) {
            continue;
        }

        curHeight = get_surface_height_at_location(x, z, surf);

        if (bottomHeight != FLOOR_LOWER_LIMIT && curHeight > bottomHeight) {
            continue;
        }

        if (curHeight > height) {
            height = curHeight;
            *pheight = curHeight;
            floor = surf;
        }
    }

    return floor;
}

/**
 * Find the height of the highest floor below a point.
 */
f32 find_floor_excluding_objects(f32 x, f32 y, f32 z, struct Surface **floor, struct Object *owner,
                                 struct Object *attachment) {
    PUPPYPRINT_ADD_COUNTER(gPuppyCallCounter.collision_floor);
    PUPPYPRINT_GET_COLLISION_SNAPSHOT();
    f32 height = FLOOR_LOWER_LIMIT;
    *floor = NULL;
    if (is_outside_level_bounds(x, z)) {
        profiler_collision_update(first);
        return height;
    }
    s32 cellX = GET_CELL_COORD(x);
    s32 cellZ = GET_CELL_COORD(z);
    for (s32 dynamic = 0; dynamic < 2; dynamic++) {
        struct SurfaceQueryIterator candidates =
            surface_query_cell(cellX, cellZ, SPATIAL_PARTITION_FLOORS,
                               dynamic ? SURFACE_QUERY_DYNAMIC : SURFACE_QUERY_STATIC);
        struct Surface *surface;
        while ((surface = surface_query_next(&candidates)) != NULL) {
#if COLLISION_PROFILING
            COLLISION_PROFILE_COUNT(COLLISION_PROFILE_FLOOR_NODES);
#endif
            if ((owner != NULL && surface->object == owner)
                || (attachment != NULL && surface->object == attachment)
                || surface->type == SURFACE_INTANGIBLE || surface->type == SURFACE_CAMERA_BOUNDARY
                || (surface->type == SURFACE_VANISH_CAP_WALLS && owner != NULL
                    && (owner->activeFlags & ACTIVE_FLAG_MOVE_THROUGH_GRATE))
                || !check_within_floor_triangle_bounds((s32) x, (s32) z, surface)) {
                continue;
            }
            f32 candidate = get_surface_height_at_location(x, z, surface);
            if (candidate > height && candidate <= y + FIND_FLOOR_BUFFER) {
                height = candidate;
                *floor = surface;
            }
        }
    }
    profiler_collision_update(first);
    return height;
}

static f32 find_platform_floor_uncached(f32 xPos, f32 yPos, f32 zPos, struct Surface **floor) {
    s32 x = (s32) xPos, y = (s32) yPos, z = (s32) zPos;
    if (gCollisionFlags != 0 || is_outside_level_bounds(x, z)) {
        return find_floor(xPos, yPos, zPos, floor);
    }
    s32 cellX = GET_CELL_COORD(x), cellZ = GET_CELL_COORD(z);
    if (gStaticObjectFloorCells[cellZ][cellX]) {
        return find_floor(xPos, yPos, zPos, floor);
    }

    f32 height = FLOOR_LOWER_LIMIT;
    struct SurfaceQueryIterator objects =
        surface_query_cell(cellX, cellZ, SPATIAL_PARTITION_FLOORS, SURFACE_QUERY_DYNAMIC);
    *floor = find_floor_from_list(objects, x, y, z, &height);
    if (*floor == NULL || (*floor)->object == NULL || absf(yPos - height) >= 4.0f) {
        *floor = NULL;
        return FLOOR_LOWER_LIMIT;
    }

    // The dynamic floor wins equality. Only strictly higher terrain can veto it.
    struct SurfaceQueryIterator terrain =
        surface_query_cell(cellX, cellZ, SPATIAL_PARTITION_FLOORS, SURFACE_QUERY_STATIC);
    if (find_static_floor_from_list(terrain, x, y, z, &height) != NULL) {
        *floor = NULL;
    }
    return height;
}

f32 find_floor_height(f32 x, f32 y, f32 z) {
    struct Surface *floor;
    return find_floor(x, y, z, &floor);
}

/**
 * Find the highest dynamic floor under a given position. Perhaps originally static
 * and dynamic floors were checked separately.
 */
f32 unused_find_dynamic_floor(f32 xPos, f32 yPos, f32 zPos, struct Surface **pfloor) {
    f32 floorHeight = FLOOR_LOWER_LIMIT;

    // Would normally cause PUs, but dynamic floors unload at that range.
    s32 x = xPos;
    s32 y = yPos;
    s32 z = zPos;

    // Each level is split into cells to limit load, find the appropriate cell.
    s32 cellX = GET_CELL_COORD(x);
    s32 cellZ = GET_CELL_COORD(z);

    struct SurfaceQueryIterator surfaceList =
        surface_query_cell(cellX, cellZ, SPATIAL_PARTITION_FLOORS, SURFACE_QUERY_DYNAMIC);

    *pfloor = find_floor_from_list(surfaceList, x, y, z, &floorHeight);

    return floorHeight;
}

struct MarioPlatformFloorCache {
    s32 x, y, z;
    u32 frame, generation;
    u8 filters, valid;
    s16 type;
    const void *list;
    struct Surface *floor;
    f32 height;
};

// Stationary Mario can also reuse a static result across frames within a generation.
static struct MarioPlatformFloorCache sMarioPlatformFloorCache;

static u8 platform_floor_actor_filters(void) {
    return (o == gMarioObject ? 2 : 0)
           | (o != NULL
              && ((o->activeFlags & ACTIVE_FLAG_MOVE_THROUGH_GRATE)
                  || (o == gMarioObject && (gMarioState->flags & MARIO_VANISH_CAP))));
}

static s32 platform_floor_filters_match(s32 cellX, s32 cellZ) {
    if (sMarioPlatformFloorCache.filters == platform_floor_actor_filters()) {
        return TRUE;
    }
    // With one ordinary floor the Mario-only and grate filters are irrelevant.
    struct SurfaceQueryIterator list =
        surface_query_cell(cellX, cellZ, SPATIAL_PARTITION_FLOORS, SURFACE_QUERY_STATIC);
    struct Surface *surface = surface_query_next(&list);
    return surface != NULL && surface_query_is_empty(list) && surface->type != SURFACE_MARIO_ONLY_GRIPPY
           && surface->type != SURFACE_VANISH_CAP_WALLS;
}

f32 find_mario_platform_floor(f32 xPos, f32 yPos, f32 zPos, struct Surface **floor) {
    s32 x = (s32) xPos, y = (s32) yPos, z = (s32) zPos;
    if (gCollisionFlags == 0 && sMarioPlatformFloorCache.valid
        && sMarioPlatformFloorCache.frame == gGlobalTimer
        && sMarioPlatformFloorCache.generation == gStaticSurfaceGeneration
        && sMarioPlatformFloorCache.x == x && sMarioPlatformFloorCache.y == y
        && sMarioPlatformFloorCache.z == z
        && platform_floor_filters_match(GET_CELL_COORD(x), GET_CELL_COORD(z))
        && surface_query_cell_is_empty(GET_CELL_COORD(x), GET_CELL_COORD(z), SPATIAL_PARTITION_FLOORS,
                                       SURFACE_QUERY_DYNAMIC)) {
        *floor = sMarioPlatformFloorCache.floor;
        return sMarioPlatformFloorCache.height;
    }
    return find_platform_floor_uncached(xPos, yPos, zPos, floor);
}

// Find the highest floor under a given position and return the height.
#define SHARED_FLOOR_RESULTS_SIZE 16
struct SharedFloorResult {
    s32 x, y, z;
    u32 frame, generation;
    u8 filters, valid;
    s16 type;
    const void *list;
    struct Surface *floor;
    f32 height;
};

static struct SharedFloorResult sSharedFloorResults[SHARED_FLOOR_RESULTS_SIZE];

f32 find_floor(f32 xPos, f32 yPos, f32 zPos, struct Surface **pfloor) {
    PUPPYPRINT_ADD_COUNTER(gPuppyCallCounter.collision_floor);
    PUPPYPRINT_GET_COLLISION_SNAPSHOT();

    f32 height = FLOOR_LOWER_LIMIT;
    f32 dynamicHeight = FLOOR_LOWER_LIMIT;

    //! (Parallel Universes) Because position is casted to an s16, reaching higher
    //  float locations can return floors despite them not existing there.
    //  (Dynamic floors will unload due to the range.)
    s32 x = xPos;
    s32 y = yPos;
    s32 z = zPos;

    *pfloor = NULL;

    if (is_outside_level_bounds(x, z)) {
        profiler_collision_update(first);
        return height;
    }
    // Each level is split into cells to limit load, find the appropriate cell.
    s32 cellX = GET_CELL_COORD(x);
    s32 cellZ = GET_CELL_COORD(z);

    struct SurfaceQueryIterator surfaceList;
    struct Surface *floor = NULL;
    struct Surface *dynamicFloor = NULL;

    s32 includeDynamic = !(gCollisionFlags & COLLISION_FLAG_EXCLUDE_DYNAMIC);
    struct SharedFloorResult *entry = NULL;
    struct SurfaceQueryIterator staticFloors =
        surface_query_cell(cellX, cellZ, SPATIAL_PARTITION_FLOORS, SURFACE_QUERY_STATIC);
    const void *list = surface_query_identity(staticFloors);
    u8 filters = 0;
    s32 hasDynamic =
        includeDynamic
        && !surface_query_cell_is_empty(cellX, cellZ, SPATIAL_PARTITION_FLOORS, SURFACE_QUERY_DYNAMIC);
    if (gCollisionFlags == 0 && !hasDynamic) {
        // Match floor selection, including pass-through grates and Mario-only terrain.
        filters = platform_floor_actor_filters();
        if (o != NULL && o == gMarioObject && sMarioPlatformFloorCache.valid
            && sMarioPlatformFloorCache.generation == gStaticSurfaceGeneration
            && sMarioPlatformFloorCache.list == list
            && sMarioPlatformFloorCache.type == sMarioPlatformFloorCache.floor->type
            && sMarioPlatformFloorCache.x == x && sMarioPlatformFloorCache.y == y
            && sMarioPlatformFloorCache.z == z && sMarioPlatformFloorCache.filters == filters
            && gMarioState->vel[0] == 0.0f && gMarioState->vel[1] == 0.0f
            && gMarioState->vel[2] == 0.0f) {
            struct Surface *cached = sMarioPlatformFloorCache.floor;
            f32 currentHeight = (cached->flags & SURFACE_FLAG_FIXED_HEIGHT)
                                    ? -cached->originOffset
                                    : get_surface_height_at_location(x, z, cached);
            if (currentHeight == sMarioPlatformFloorCache.height) {
                floor = cached;
                height = sMarioPlatformFloorCache.height;
                sMarioPlatformFloorCache.frame = gGlobalTimer;
                goto report_floor;
            }
        }
        u32 hash = (u32) x * 40503u ^ (u32) y * 3571u ^ (u32) z * 9176u;
        hash ^= hash >> 9;
        entry = &sSharedFloorResults[hash & (SHARED_FLOOR_RESULTS_SIZE - 1)];
        if (entry->valid && entry->frame == gGlobalTimer
            && entry->generation == gStaticSurfaceGeneration && entry->filters == filters
            && entry->list == list && (entry->floor == NULL || entry->floor->type == entry->type)
            && entry->x == x && entry->y == y && entry->z == z) {
            floor = entry->floor;
            height = entry->height;
            goto publish_platform_floor;
        }
    }

    if (hasDynamic) {
        // Check for surfaces belonging to objects.
        surfaceList = surface_query_cell(cellX, cellZ, SPATIAL_PARTITION_FLOORS, SURFACE_QUERY_DYNAMIC);
        dynamicFloor = find_floor_from_list(surfaceList, x, y, z, &dynamicHeight);

        // In the next check, only check for floors higher than the previous check.
        height = dynamicHeight;
    }

    // Check for surfaces that are a part of level geometry.
    surfaceList = staticFloors;
    floor = find_static_floor_from_list(surfaceList, x, y, z, &height);

    // Use the higher floor.
    if (includeDynamic && height <= dynamicHeight) {
        floor = dynamicFloor;
        height = dynamicHeight;
    }

    if (entry != NULL) {
        *entry = (struct SharedFloorResult){ x,
                                             y,
                                             z,
                                             gGlobalTimer,
                                             gStaticSurfaceGeneration,
                                             filters,
                                             TRUE,
                                             floor != NULL ? floor->type : 0,
                                             list,
                                             floor,
                                             height };
    }

publish_platform_floor:
    if (floor != NULL && o != NULL && o == gMarioObject && gCollisionFlags == 0 && !hasDynamic) {
        sMarioPlatformFloorCache.x = x;
        sMarioPlatformFloorCache.y = y;
        sMarioPlatformFloorCache.z = z;
        sMarioPlatformFloorCache.frame = gGlobalTimer;
        sMarioPlatformFloorCache.generation = gStaticSurfaceGeneration;
        sMarioPlatformFloorCache.filters = platform_floor_actor_filters();
        sMarioPlatformFloorCache.type = floor->type;
        sMarioPlatformFloorCache.list = list;
        sMarioPlatformFloorCache.floor = floor;
        sMarioPlatformFloorCache.height = height;
        sMarioPlatformFloorCache.valid = TRUE;
    }

    // To prevent accidentally leaving the floor tangible, stop checking for it.
    gCollisionFlags &= ~(COLLISION_FLAG_RETURN_FIRST | COLLISION_FLAG_EXCLUDE_DYNAMIC
                         | COLLISION_FLAG_INCLUDE_INTANGIBLE);
report_floor:
    // If a floor was missed, increment the debug counter.
    if (floor == NULL) {
        gNumFindFloorMisses++;
    }

    // Return the floor.
    *pfloor = floor;
#ifdef VANILLA_DEBUG
    // Increment the debug tracker.
    gNumCalls.floor++;
#endif

    profiler_collision_update(first);
    return height;
}

#if JRB_PERF_TRIALS
// Build a reusable certificate for a static floor subcell. Mode 1 counts
// eligible queries, while mode 2 uses the certificate to narrow the search.
enum JrbReceiverCellState {
    JRB_RECEIVER_UNBUILT,
    JRB_RECEIVER_EMPTY,
    JRB_RECEIVER_SINGLE,
    JRB_RECEIVER_MULTIPLE,
};

#define JRB_RECEIVER_SUBCELL_SIZE 64
#define JRB_RECEIVER_SUBCELL_CACHE_SIZE 64
_Static_assert(CELL_SIZE % JRB_RECEIVER_SUBCELL_SIZE == 0,
               "Shadow receiver subcells must stay inside collision cells");
volatile u32 gJrbSubcellReceiverMode;
u32 gJrbSubcellReceiverRequests, gJrbSubcellReceiverDynamic, gJrbSubcellReceiverSingle;
u32 gJrbSubcellReceiverEmpty, gJrbSubcellReceiverMultiple, gJrbSubcellReceiverFallback;
u32 gJrbSubcellReceiverHandled, gJrbSubcellReceiverMisses;
struct JrbSubcellReceiverCertificate {
    u32 generation;
    struct Surface *candidate;
    s32 subX, subZ;
    u8 state;
};
static struct JrbSubcellReceiverCertificate sJrbSubcellReceiverCells[JRB_RECEIVER_SUBCELL_CACHE_SIZE];
u32 gJrbSubcellReceiverBuilds, gJrbSubcellReceiverCacheHits;
u32 gJrbSubcellReceiverScanned, gJrbSubcellReceiverRejected;

// A native floor edge accepts edge >= 0. Reject a whole integer subcell only
// when one edge is strictly negative at every corner. Bound both native s32
// products and their difference to avoid relying on signed-overflow behavior.
static s32 jrb_subcell_outside_floor(struct Surface *surface, s32 minX, s32 minZ) {
    s16 *vertices[3] = { surface->vertex1, surface->vertex2, surface->vertex3 };
    for (s32 edge = 0; edge < 3; edge++) {
        s16 *a = vertices[edge], *b = vertices[(edge + 1) % 3];
        s32 excludes = TRUE;
        for (s32 corner = 0; corner < 4; corner++) {
            s32 x = minX + ((corner & 1) ? JRB_RECEIVER_SUBCELL_SIZE - 1 : 0);
            s32 z = minZ + ((corner & 2) ? JRB_RECEIVER_SUBCELL_SIZE - 1 : 0);
            s64 first = (s64) (a[2] - z) * (b[0] - a[0]);
            s64 second = (s64) (a[0] - x) * (b[2] - a[2]);
            s64 result = first - second;
            if (first < (-2147483647LL - 1) || first > 2147483647LL || second < (-2147483647LL - 1)
                || second > 2147483647LL || result < (-2147483647LL - 1) || result >= 0) {
                excludes = FALSE;
                break;
            }
        }
        if (excludes) {
            return TRUE;
        }
    }
    return FALSE;
}

s32 jrb_trial_subcell_receiver(f32 xPos, f32 yPos, f32 zPos, struct Surface **pfloor, f32 *pheight) {
    gJrbSubcellReceiverRequests++;
    // Preserve native casts while bounding them and the y + buffer addition.
    if (gCollisionFlags != 0
        || !(xPos > -LEVEL_BOUNDARY_MAX && xPos < LEVEL_BOUNDARY_MAX && zPos > -LEVEL_BOUNDARY_MAX
             && zPos < LEVEL_BOUNDARY_MAX && yPos >= -1073741824.0f && yPos <= 1073741824.0f)) {
        gJrbSubcellReceiverFallback++;
        return FALSE;
    }
    s32 x = xPos;
    s32 y = yPos;
    s32 z = zPos;
    if (is_outside_level_bounds(x, z)) {
        gJrbSubcellReceiverFallback++;
        return FALSE;
    }
    s32 cellX = GET_CELL_COORD(x), cellZ = GET_CELL_COORD(z);
    // Leave pending ship materialization in the native collision path.
    s32 dynamic = gDynamicSurfacePartition[cellZ][cellX][SPATIAL_PARTITION_FLOORS] != NULL;
#if ROCKING_SHIP_LAZY_COLLISION
    dynamic |= (gRockingShipPendingRows[cellZ] & (1u << cellX)) != 0;
#endif
    if (dynamic) {
        gJrbSubcellReceiverDynamic++;
        return FALSE;
    }
    s32 subX = (x + LEVEL_BOUNDARY_MAX) / JRB_RECEIVER_SUBCELL_SIZE;
    s32 subZ = (z + LEVEL_BOUNDARY_MAX) / JRB_RECEIVER_SUBCELL_SIZE;
    u32 hash = ((u32) subX * 31u) ^ ((u32) subZ * 17u);
    hash ^= hash >> 6;
    struct JrbSubcellReceiverCertificate *entry =
        &sJrbSubcellReceiverCells[hash & (JRB_RECEIVER_SUBCELL_CACHE_SIZE - 1)];
    if (entry->state == JRB_RECEIVER_UNBUILT || entry->generation != gStaticSurfaceGeneration
        || entry->subX != subX || entry->subZ != subZ) {
        gJrbSubcellReceiverBuilds++;
        struct SurfaceQueryIterator scan =
            surface_query_cell(cellX, cellZ, SPATIAL_PARTITION_FLOORS, SURFACE_QUERY_STATIC);
        struct Surface *candidate;
        s32 minX = subX * JRB_RECEIVER_SUBCELL_SIZE - LEVEL_BOUNDARY_MAX;
        s32 minZ = subZ * JRB_RECEIVER_SUBCELL_SIZE - LEVEL_BOUNDARY_MAX;
        entry->candidate = NULL;
        entry->state = JRB_RECEIVER_EMPTY;
        while ((candidate = surface_query_next(&scan)) != NULL) {
            gJrbSubcellReceiverScanned++;
            if (jrb_subcell_outside_floor(candidate, minX, minZ)) {
                gJrbSubcellReceiverRejected++;
                continue;
            }
            if (entry->candidate != NULL) {
                entry->state = JRB_RECEIVER_MULTIPLE;
                break;
            }
            entry->candidate = candidate;
            entry->state = JRB_RECEIVER_SINGLE;
        }
        entry->generation = gStaticSurfaceGeneration;
        entry->subX = subX;
        entry->subZ = subZ;
    } else {
        gJrbSubcellReceiverCacheHits++;
    }
    if (entry->state == JRB_RECEIVER_EMPTY) {
        gJrbSubcellReceiverEmpty++;
        return FALSE;
    }
    if (entry->state == JRB_RECEIVER_MULTIPLE) {
        gJrbSubcellReceiverMultiple++;
        return FALSE;
    }
    gJrbSubcellReceiverSingle++;
    if (gJrbSubcellReceiverMode != 2) {
        return FALSE;
    }
    // Reuse the exact native solver on a certified one-node list. This eliminates
    // the general query dispatch while retaining triangle testing and native FP arithmetic.
    struct SurfaceNode node;
    node.surface = entry->candidate;
    node.next = NULL;
    PUPPYPRINT_ADD_COUNTER(gPuppyCallCounter.collision_floor);
    PUPPYPRINT_GET_COLLISION_SNAPSHOT();
    f32 height = FLOOR_LOWER_LIMIT;
    struct Surface *floor = find_floor_from_list(surface_query_list(&node), x, y, z, &height);
    if (floor != NULL && o != NULL && o == gMarioObject) {
        sMarioPlatformFloorCache.x = x;
        sMarioPlatformFloorCache.y = y;
        sMarioPlatformFloorCache.z = z;
        sMarioPlatformFloorCache.frame = gGlobalTimer;
        sMarioPlatformFloorCache.generation = gStaticSurfaceGeneration;
        sMarioPlatformFloorCache.filters = platform_floor_actor_filters();
        sMarioPlatformFloorCache.type = floor->type;
        sMarioPlatformFloorCache.list = surface_query_identity(
            surface_query_cell(cellX, cellZ, SPATIAL_PARTITION_FLOORS, SURFACE_QUERY_STATIC));
        sMarioPlatformFloorCache.floor = floor;
        sMarioPlatformFloorCache.height = height;
        sMarioPlatformFloorCache.valid = TRUE;
    }
    if (floor == NULL) {
        gNumFindFloorMisses++;
        gJrbSubcellReceiverMisses++;
    }
    *pfloor = floor;
    *pheight = height;
#ifdef VANILLA_DEBUG
    gNumCalls.floor++;
#endif
    profiler_collision_update(first);
    gJrbSubcellReceiverHandled++;
    return TRUE;
}
#endif

// Swept contacts are fractional. Rounding only the triangle selection and then
// evaluating its plane at the real position can extend a neighboring slope
// beyond its edge, making a downhill seam act like an invisible step.
static s32 check_within_surface_triangle_bounds_f32(f32 x, f32 z, struct Surface *surface) {
    Vec3s *vertices[3] = { &surface->vertex1, &surface->vertex2, &surface->vertex3 };
    for (s32 i = 0; i < 3; i++) {
        s16 *a = *vertices[i];
        s16 *b = *vertices[(i + 1) % 3];
        f32 edge = (a[2] - z) * (b[0] - a[0]) - (a[0] - x) * (b[2] - a[2]);
        if (surface->normal.y > 0.0f ? edge < 0.0f : edge > 0.0f) {
            return FALSE;
        }
    }
    return TRUE;
}

static f32 floor_height_at_xz(f32 x, f32 z, const struct Surface *surface) {
    // Anchor at a vertex to avoid cancellation at large world coordinates.
    return surface->vertex1[1]
           - ((x - surface->vertex1[0]) * surface->normal.x
              + (z - surface->vertex1[2]) * surface->normal.z)
                 / surface->normal.y;
}

// A risen endpoint plane needs a finite starting footprint. Adjacent faces on
// the same platform preserve horizontal travel across its shared top edges.
static s32 find_air_step_floor_contact_for_owner(const Vec3f start, const Vec3f next, Vec3f contact,
                                                 struct Surface **floor, s16 queryFlags,
                                                 struct Object *requiredOwner) {
    PUPPYPRINT_ADD_COUNTER(gPuppyCallCounter.collision_floor);
    PUPPYPRINT_GET_COLLISION_SNAPSHOT();
    s32 minX =
        GET_CELL_COORD(CLAMP(MIN(start[0], next[0]), -LEVEL_BOUNDARY_MAX + 1, LEVEL_BOUNDARY_MAX - 1));
    s32 maxX =
        GET_CELL_COORD(CLAMP(MAX(start[0], next[0]), -LEVEL_BOUNDARY_MAX + 1, LEVEL_BOUNDARY_MAX - 1));
    s32 minZ =
        GET_CELL_COORD(CLAMP(MIN(start[2], next[2]), -LEVEL_BOUNDARY_MAX + 1, LEVEL_BOUNDARY_MAX - 1));
    s32 maxZ =
        GET_CELL_COORD(CLAMP(MAX(start[2], next[2]), -LEVEL_BOUNDARY_MAX + 1, LEVEL_BOUNDARY_MAX - 1));
    f32 nearest = 2.0f;
    *floor = NULL;
    for (s32 z = minZ; z <= maxZ; z++) {
        for (s32 x = minX; x <= maxX; x++) {
            struct SurfaceQueryIterator lists[2] = {
                surface_query_cell(x, z, SPATIAL_PARTITION_FLOORS, SURFACE_QUERY_STATIC),
                surface_query_cell(x, z, SPATIAL_PARTITION_FLOORS,
                                   (queryFlags & COLLISION_FLAG_EXCLUDE_DYNAMIC)
                                       ? SURFACE_QUERY_EMPTY
                                       : SURFACE_QUERY_DYNAMIC)
            };
            for (s32 list = 0; list < 2; list++) {
                struct Surface *surface;
                while ((surface = surface_query_next(&lists[list])) != NULL) {
#if COLLISION_PROFILING
                    COLLISION_PROFILE_COUNT(COLLISION_PROFILE_FLOOR_NODES);
#endif
                    if (requiredOwner != NULL
                        && (surface->object != requiredOwner
                            || !check_within_surface_triangle_bounds_f32(start[0], start[2],
                                                                         surface))) {
                        continue;
                    }
                    if ((list == 0 && surface->lowerY > MAX(start[1], next[1]))
                        || surface->upperY < MIN(start[1], next[1])
                        || surface_is_passable_vanish(surface)) {
                        continue;
                    }
                    if (surface->type == SURFACE_INTANGIBLE
                        && !(queryFlags & COLLISION_FLAG_INCLUDE_INTANGIBLE)) {
                        continue;
                    }
                    if (queryFlags & COLLISION_FLAG_CAMERA) {
                        if (surface->flags & SURFACE_FLAG_NO_CAM_COLLISION) {
                            continue;
                        }
                    } else if (surface->type == SURFACE_CAMERA_BOUNDARY) {
                        continue;
                    }
                    // Use the same plane evaluation as the supported start so
                    // a grounded origin is exactly on the plane, not behind it.
                    f32 startHeight = floor_height_at_xz(start[0], start[2], surface);
                    f32 from = start[1] - startHeight;
                    f32 to = next[1] - floor_height_at_xz(next[0], next[2], surface);
                    if (to > 0.0f) {
                        continue;
                    }
                    f32 fraction;
                    if (from < 0.0f) {
                        // Platforms update before Mario. Catch a top that has
                        // already risen through his feet only when its previous
                        // plane was below him and his footprint is on this face.
                        if (list == 0
                            || !check_within_surface_triangle_bounds_f32(start[0], start[2], surface)) {
                            continue;
                        }
                        Vec3f point = { start[0], startHeight, start[2] };
                        Vec3f normal = { surface->normal.x, surface->normal.y, surface->normal.z };
                        f32 rise = object_platform_motion_floor_rise_at(surface->object, point, normal);
                        if (rise <= 0.0f || from < -rise) {
                            continue;
                        }
                        fraction = 0.0f;
                    } else {
                        if (from <= to) {
                            continue;
                        }
                        fraction = from / (from - to);
                    }
                    if (fraction >= nearest) {
                        continue;
                    }
                    Vec3f candidate;
                    for (s32 axis = 0; axis < 3; axis++) {
                        candidate[axis] = start[axis] + (next[axis] - start[axis]) * fraction;
                    }
                    if (from < 0.0f) {
                        candidate[1] = startHeight;
                    }
                    if (is_outside_level_bounds(candidate[0], candidate[2])
                        || !check_within_surface_triangle_bounds_f32(candidate[0], candidate[2],
                                                                     surface)) {
                        continue;
                    }
                    vec3f_copy(contact, candidate);
                    *floor = surface;
                    nearest = fraction;
                }
            }
        }
    }
    profiler_collision_update(first);
    return *floor != NULL;
}

static __attribute__((cold)) s32 moving_floor_has_start_support(struct Surface *surface,
                                                                const Vec3f airStart, f32 x, f32 y,
                                                                f32 z) {
    if (check_within_surface_triangle_bounds_f32(airStart[0], airStart[2], surface)) {
        return TRUE;
    }
    // A start face must supply a real front-side contact; an extended plane is insufficient.
    Vec3f next = { x, y, z };
    Vec3f contact;
    struct Surface *contactFloor;
    return find_air_step_floor_contact_for_owner(airStart, next, contact, &contactFloor,
                                                 gCollisionFlags, surface->object);
}

void get_air_step_floor_start(const Vec3f pos, struct Surface *floor, f32 floorHeight, Vec3f start) {
    vec3f_copy(start, pos);
    if (floor == NULL || floor->normal.y <= 0.0f || pos[1] != floorHeight
        || !check_within_surface_triangle_bounds_f32((s32) pos[0], (s32) pos[2], floor)) {
        return;
    }
    // Ground queries round X/Z to integers. Use the actual support plane for
    // collision queries only; do not move Mario or grant a below-ledge upwarp.
    // The rounded footprint also preserves contact across coplanar seams.
    start[1] = MAX(start[1], floor_height_at_xz(pos[0], pos[2], floor));
}

static f32 find_vertical_surface_precise(f32 x, f32 y, f32 z, struct Surface **result, s32 ceiling,
                                         const Vec3f airStart) {
    const f32 coordinatePadding = 1.0f;
    f32 height = ceiling ? CELL_HEIGHT_LIMIT : FLOOR_LOWER_LIMIT;
    f32 limit = ceiling ? y : y + FIND_FLOOR_BUFFER;
    s32 partition = ceiling ? SPATIAL_PARTITION_CEILS : SPATIAL_PARTITION_FLOORS;
    *result = NULL;
    if (is_outside_level_bounds(x, z)) {
        return height;
    }

    s32 cellX = GET_CELL_COORD(x);
    s32 cellZ = GET_CELL_COORD(z);
    struct SurfaceQueryIterator lists[2] = {
        surface_query_cell(cellX, cellZ, partition,
                           (gCollisionFlags & COLLISION_FLAG_EXCLUDE_DYNAMIC) ? SURFACE_QUERY_EMPTY
                                                                              : SURFACE_QUERY_DYNAMIC),
        surface_query_cell(cellX, cellZ, partition, SURFACE_QUERY_STATIC)
    };
    // Match the existing height rejection; X/Z padding keeps edge rounding
    // conservative. Exact fractional triangle tests still select every contact.
    Vec3f minimum = { x - coordinatePadding, ceiling ? limit : -32768.0f, z - coordinatePadding };
    Vec3f maximum = { x + coordinatePadding, ceiling ? 32767.0f : limit, z + coordinatePadding };
    for (s32 i = 0; i < 2; i++) {
        for (struct Surface *surface = surface_query_next_in_bounds(&lists[i], minimum, maximum);
             surface != NULL; surface = surface_query_next_in_bounds(&lists[i], minimum, maximum)) {
#if COLLISION_PROFILING
            COLLISION_PROFILE_COUNT(ceiling ? COLLISION_PROFILE_CEIL_NODES
                                            : COLLISION_PROFILE_FLOOR_NODES);
#endif
            if (!ceiling && surface->upperY < height) {
                break;
            }
            if (ceiling ? limit > surface->upperY : limit < surface->lowerY) {
                continue;
            }
            if (surface_is_passable_vanish(surface)) {
                continue;
            }
            if (!ceiling && surface->type == SURFACE_INTANGIBLE
                && !(gCollisionFlags & COLLISION_FLAG_INCLUDE_INTANGIBLE)) {
                continue;
            }
            if (gCollisionFlags & COLLISION_FLAG_CAMERA) {
                if (surface->flags & SURFACE_FLAG_NO_CAM_COLLISION) {
                    continue;
                }
            } else if (surface->type == SURFACE_CAMERA_BOUNDARY) {
                continue;
            }
            if (!check_within_surface_triangle_bounds_f32(x, z, surface)) {
                continue;
            }
            f32 candidate = floor_height_at_xz(x, z, surface);
            // A floor already below the destination feet is safe to reference.
            // Its extended plane can be above the takeoff point at a crest.
            // Only a possible landing needs the below-plane rejection.
            if (airStart != NULL && candidate >= y) {
                f32 startPlaneY = floor_height_at_xz(airStart[0], airStart[2], surface);
                if (airStart[1] < startPlaneY) {
                    Vec3f point = { airStart[0], startPlaneY, airStart[2] };
                    Vec3f normal = { surface->normal.x, surface->normal.y, surface->normal.z };
                    f32 rise = object_platform_motion_floor_rise_at(surface->object, point, normal);
                    if (airStart[1] < startPlaneY - rise) {
                        continue;
                    }
                    if (!moving_floor_has_start_support(surface, airStart, x, y, z)) {
                        continue;
                    }
                }
            }

            if (ceiling ? (candidate < limit || candidate >= height)
                        : (candidate > limit || candidate <= height)) {
                continue;
            }
            height = candidate;
            *result = surface;
            if (height == limit || (gCollisionFlags & COLLISION_FLAG_RETURN_FIRST)) {
                break;
            }
        }
    }
    gCollisionFlags &= ~(COLLISION_FLAG_RETURN_FIRST | COLLISION_FLAG_EXCLUDE_DYNAMIC
                         | COLLISION_FLAG_INCLUDE_INTANGIBLE);
    return height;
}

// Entries belong to one movement call with stable geometry and grate eligibility.
static f32 find_vertical_surface_cache_entry(f32 x, f32 y, f32 z, struct Surface **result, s32 ceiling,
                                             struct SurfaceQueryCache *cache) {
    s16 flags = gCollisionFlags;
    for (s32 i = 0; i < cache->count; i++) {
        struct SurfaceQueryCacheEntry *entry = &cache->entries[i];
        if (entry->ceiling == ceiling && entry->flags == flags && entry->position[0] == x
            && entry->position[1] == y && entry->position[2] == z) {
            *result = entry->surface;
            gCollisionFlags = entry->remainingFlags;
            return entry->height;
        }
    }
    f32 height = find_vertical_surface_precise(x, y, z, result, ceiling, NULL);
    struct SurfaceQueryCacheEntry *entry = &cache->entries[cache->next];
    vec3f_set(entry->position, x, y, z);
    entry->surface = *result;
    entry->height = height;
    entry->flags = flags;
    entry->remainingFlags = gCollisionFlags;
    entry->ceiling = ceiling;
    cache->next = (cache->next + 1) % SURFACE_QUERY_CACHE_SIZE;
    cache->count = MIN(cache->count + 1, SURFACE_QUERY_CACHE_SIZE);
    return height;
}

// Keep uncached requests out of the cache lookup's register-saving frame.
static ALWAYS_INLINE f32 find_vertical_surface_cached(f32 x, f32 y, f32 z, struct Surface **result,
                                                      s32 ceiling, struct SurfaceQueryCache *cache) {
    if (cache == NULL || cache->count < 0) {
        return find_vertical_surface_precise(x, y, z, result, ceiling, NULL);
    }
    return find_vertical_surface_cache_entry(x, y, z, result, ceiling, cache);
}

f32 find_floor_precise_cached(f32 x, f32 y, f32 z, struct Surface **floor,
                              struct SurfaceQueryCache *cache) {
    PUPPYPRINT_ADD_COUNTER(gPuppyCallCounter.collision_floor);
    PUPPYPRINT_GET_COLLISION_SNAPSHOT();
    f32 height = find_vertical_surface_cached(x, y, z, floor, FALSE, cache);
    if (*floor == NULL) {
        gNumFindFloorMisses++;
    }
#ifdef VANILLA_DEBUG
    gNumCalls.floor++;
#endif
    profiler_collision_update(first);
    return height;
}

f32 find_floor_precise(f32 x, f32 y, f32 z, struct Surface **floor) {
    return find_floor_precise_cached(x, y, z, floor, NULL);
}

// Catch the earliest front-side crossing that an endpoint floor lookup can miss at a ridge.
// queryFlags are captured before that lookup consumes its one-shot flags.
s32 find_air_step_floor_contact(const Vec3f start, const Vec3f next, Vec3f contact,
                                struct Surface **floor, s16 queryFlags) {
    return find_air_step_floor_contact_for_owner(start, next, contact, floor, queryFlags, NULL);
}

f32 find_floor_for_air_step_with_obstacle(const Vec3f startPos, const Vec3f nextPos,
                                          struct Surface **floor, struct Surface **obstacle) {
    s16 collisionFlags = gCollisionFlags;
    f32 height = find_floor(nextPos[0], nextPos[1], nextPos[2], floor);
    if (obstacle != NULL) {
        *obstacle = NULL;
    }
    if (*floor != NULL && height > startPos[1]) {
        struct Surface *bufferedFloor = *floor;
        if (obstacle != NULL
            && !check_within_surface_triangle_bounds_f32(nextPos[0], nextPos[2], bufferedFloor)) {
            // Integer X/Z can choose the other half of a tread. Remap only
            // this rare rejected candidate to the actual finite footprint.
            gCollisionFlags = collisionFlags;
            find_floor_precise(nextPos[0], nextPos[1], nextPos[2], &bufferedFloor);
        }
        // The height buffer can select a ledge Mario has already fallen below.
        // Keep real plane crossings (including slopes), but reject side upwarps.
        gCollisionFlags = collisionFlags;
        PUPPYPRINT_ADD_COUNTER(gPuppyCallCounter.collision_floor);
        PUPPYPRINT_GET_COLLISION_SNAPSHOT();
        height =
            find_vertical_surface_precise(nextPos[0], nextPos[1], nextPos[2], floor, FALSE, startPos);
        if (obstacle != NULL && bufferedFloor != NULL && bufferedFloor != *floor
            && check_within_surface_triangle_bounds_f32(nextPos[0], nextPos[2], bufferedFloor)
            && floor_height_at_xz(nextPos[0], nextPos[2], bufferedFloor) > height) {
            *obstacle = bufferedFloor;
        }
        if (*floor == NULL) {
            gNumFindFloorMisses++;
        }
#ifdef VANILLA_DEBUG
        gNumCalls.floor++;
#endif
        profiler_collision_update(first);
    }
    return height;
}

f32 find_floor_for_air_step(const Vec3f startPos, const Vec3f nextPos, struct Surface **floor) {
    return find_floor_for_air_step_with_obstacle(startPos, nextPos, floor, NULL);
}

f32 find_ceil_precise_cached(f32 x, f32 y, f32 z, struct Surface **ceil,
                             struct SurfaceQueryCache *cache) {
    PUPPYPRINT_ADD_COUNTER(gPuppyCallCounter.collision_ceil);
    PUPPYPRINT_GET_COLLISION_SNAPSHOT();
    f32 height = find_vertical_surface_cached(x, y, z, ceil, TRUE, cache);
#ifdef VANILLA_DEBUG
    gNumCalls.ceil++;
#endif
    profiler_collision_update(first);
    return height;
}

f32 find_ceil_precise(f32 x, f32 y, f32 z, struct Surface **ceil) {
    return find_ceil_precise_cached(x, y, z, ceil, NULL);
}

f32 find_room_floor(f32 x, f32 y, f32 z, struct Surface **pfloor) {
    gCollisionFlags |= (COLLISION_FLAG_EXCLUDE_DYNAMIC | COLLISION_FLAG_INCLUDE_INTANGIBLE);

    return find_floor(x, y, z, pfloor);
}

/**
 * Get the room index at a given position.
 */
s32 get_room_at_pos(f32 x, f32 y, f32 z) {
    if (gCurrentArea->surfaceRooms != NULL) {
        struct Surface *floor;

        find_room_floor(x, y, z, &floor);

        if (floor != NULL) {
            return floor->room;
        }
    }

    return -1;
}

/**
 * Find the highest water floor under a given position and return the height.
 */
f32 find_water_floor(s32 xPos, s32 yPos, s32 zPos, struct Surface **pfloor) {
    f32 height = FLOOR_LOWER_LIMIT;

    s32 x = xPos;
    s32 y = yPos;
    s32 z = zPos;

    if (is_outside_level_bounds(x, z)) {
        return height;
    }

    // Each level is split into cells to limit load, find the appropriate cell.
    s32 cellX = GET_CELL_COORD(x);
    s32 cellZ = GET_CELL_COORD(z);

    // Check for surfaces that are a part of level geometry.
    struct SurfaceQueryIterator surfaceList =
        surface_query_cell(cellX, cellZ, SPATIAL_PARTITION_WATER, SURFACE_QUERY_STATIC);
    struct Surface *floor = find_water_floor_from_list(surfaceList, x, y, z, &height);

    if (floor == NULL) {
        height = FLOOR_LOWER_LIMIT;
    } else {
        *pfloor = floor;
    }
#ifdef VANILLA_DEBUG
    // Increment the debug tracker.
    gNumCalls.floor++;
#endif
    return height;
}

/**************************************************
 *               ENVIRONMENTAL BOXES              *
 **************************************************/

#define ENVIRONMENT_REGION_VALUES 6
#define ENVIRONMENT_WATER_ID_LIMIT 50
#define ENVIRONMENT_GAS_ID_STEP 10

/**
 * Finds the height of water at a given location.
 */
s32 find_water_level_and_floor(s32 x, s32 y, s32 z, struct Surface **pfloor) {
#if !COLLISION_PROFILING && !defined(VANILLA_DEBUG)
    s32 uniformHeight;
    s32 waterCell = classify_water_cell(x, z, &uniformHeight);
#else
    s32 waterCell = classify_water_cell(x, z, NULL);
#endif
    if (waterCell == WATER_CELL_DRY) {
        // Match the old no-region path, which cleared the output floor.
        if (gEnvironmentRegions == NULL) {
            *pfloor = NULL;
        }
        return FLOOR_LOWER_LIMIT;
    }

    s32 val;
    s32 loX, hiX, loZ, hiZ;
    TerrainData *p = gEnvironmentRegions;
    struct Surface *floor = NULL;
    PUPPYPRINT_ADD_COUNTER(gPuppyCallCounter.collision_water);
    PUPPYPRINT_GET_COLLISION_SNAPSHOT();
#if !COLLISION_PROFILING && !defined(VANILLA_DEBUG)
    if (waterCell == WATER_CELL_UNIFORM) {
        profiler_collision_update(first);
        return uniformHeight;
    }
#endif
    s32 waterLevel = find_water_floor(x, y, z, &floor);

    if (p != NULL && waterLevel == FLOOR_LOWER_LIMIT) {
        s32 numRegions = *p++;

        for (s32 i = 0; i < numRegions; i++) {
            val = *p++;
            loX = *p++;
            loZ = *p++;
            hiX = *p++;
            hiZ = *p++;

            // If the location is within a water box and it is a water box.
            // Water is less than 50 val only, while above is gas and such.
            if (loX < x && x < hiX && loZ < z && z < hiZ && val < ENVIRONMENT_WATER_ID_LIMIT) {
                // Set the water height. Since this breaks, only return the first height.
                waterLevel = *p;
                break;
            }
            p++;
        }
    } else {
        *pfloor = floor;
    }

    profiler_collision_update(first);
    return waterLevel;
}

/**
 * Finds the height of water at a given location.
 */
s32 find_water_level(s32 x, s32 z) { // HACKERSM64_DO: Allow y pos
#if !COLLISION_PROFILING && !defined(VANILLA_DEBUG)
    s32 uniformHeight;
    s32 waterCell = classify_water_cell(x, z, &uniformHeight);
#else
    s32 waterCell = classify_water_cell(x, z, NULL);
#endif
    if (waterCell == WATER_CELL_DRY) {
        return FLOOR_LOWER_LIMIT;
    }

    s32 val;
    s32 loX, hiX, loZ, hiZ;
    TerrainData *p = gEnvironmentRegions;
    struct Surface *floor = NULL;
    PUPPYPRINT_ADD_COUNTER(gPuppyCallCounter.collision_water);
    PUPPYPRINT_GET_COLLISION_SNAPSHOT();
#if !COLLISION_PROFILING && !defined(VANILLA_DEBUG)
    if (waterCell == WATER_CELL_UNIFORM) {
        profiler_collision_update(first);
        return uniformHeight;
    }
#endif
    s32 waterLevel = find_water_floor(
        x, ((gCollisionFlags & COLLISION_FLAG_CAMERA) ? gLakituState.pos[1] : gMarioState->pos[1]), z,
        &floor);

    if ((p != NULL) && (waterLevel == FLOOR_LOWER_LIMIT)) {
        s32 numRegions = *p++;

        for (s32 i = 0; i < numRegions; i++) {
            val = *p++;
            loX = *p++;
            loZ = *p++;
            hiX = *p++;
            hiZ = *p++;

            // If the location is within a water box and it is a water box.
            // Water is less than 50 val only, while above is gas and such.
            if (loX <= x && x <= hiX && loZ <= z && z <= hiZ && val < ENVIRONMENT_WATER_ID_LIMIT) {
                // Set the water height. Since this breaks, only return the first height.
                waterLevel = *p;
                break;
            }
            p++;
        }
    }

    profiler_collision_update(first);

    return waterLevel;
}

/**
 * Finds the height of the poison gas (used only in HMC) at a given location.
 */
s32 find_poison_gas_level(s32 x, s32 z) {
    s32 val;
    s32 loX, hiX, loZ, hiZ;
    s32 gasLevel = FLOOR_LOWER_LIMIT;
    TerrainData *p = gEnvironmentRegions;
    PUPPYPRINT_ADD_COUNTER(gPuppyCallCounter.collision_water);
    PUPPYPRINT_GET_COLLISION_SNAPSHOT();

    if (p != NULL) {
        s32 numRegions = *p++;

        for (s32 i = 0; i < numRegions; i++) {
            val = *p;

            if (val >= ENVIRONMENT_WATER_ID_LIMIT) {
                loX = p[1];
                loZ = p[2];
                hiX = p[3];
                hiZ = p[4];

                // If the location is within a gas's box and it is a gas box.
                // Gas has a value of 50, 60, etc.
                if (loX < x && x < hiX && loZ < z && z < hiZ && val % ENVIRONMENT_GAS_ID_STEP == 0) {
                    // Set the gas height. Since this breaks, only return the first height.
                    gasLevel = p[5];
                    break;
                }
            }

            p += ENVIRONMENT_REGION_VALUES;
        }
    }

    profiler_collision_update(first);
    return gasLevel;
}

/**************************************************
 *                      DEBUG                     *
 **************************************************/

#ifdef VANILLA_DEBUG
/**
 * Finds the length of a surface list for debug purposes.
 */
static s32 surface_list_length(struct SurfaceQueryIterator list) {
    s32 count = 0;
    while (surface_query_next(&list) != NULL) {
        count++;
    }
    return count;
}

/**
 * Print the area,number of walls, how many times they were called,
 * and some allocation information.
 */
void debug_surface_list_info(f32 xPos, f32 zPos) {
    s32 numFloors = 0;
    s32 numWalls = 0;
    s32 numCeils = 0;

    s32 cellX = GET_CELL_COORD(xPos);
    s32 cellZ = GET_CELL_COORD(zPos);

    numFloors += surface_list_length(
        surface_query_cell(cellX, cellZ, SPATIAL_PARTITION_FLOORS, SURFACE_QUERY_STATIC));
    numFloors += surface_list_length(
        surface_query_cell(cellX, cellZ, SPATIAL_PARTITION_FLOORS, SURFACE_QUERY_DYNAMIC));

    numWalls += surface_list_length(
        surface_query_cell(cellX, cellZ, SPATIAL_PARTITION_WALLS, SURFACE_QUERY_STATIC));
    numWalls += surface_list_length(
        surface_query_cell(cellX, cellZ, SPATIAL_PARTITION_WALLS, SURFACE_QUERY_DYNAMIC));

    numCeils += surface_list_length(
        surface_query_cell(cellX, cellZ, SPATIAL_PARTITION_CEILS, SURFACE_QUERY_STATIC));
    numCeils += surface_list_length(
        surface_query_cell(cellX, cellZ, SPATIAL_PARTITION_CEILS, SURFACE_QUERY_DYNAMIC));

    print_debug_top_down_mapinfo("area   %x", cellZ * NUM_CELLS + cellX);

    // Names represent ground, walls, and roofs as found in SMS.
    print_debug_top_down_mapinfo("dg %d", numFloors);
    print_debug_top_down_mapinfo("dw %d", numWalls);
    print_debug_top_down_mapinfo("dr %d", numCeils);

    set_text_array_x_y(80, -3);

    print_debug_top_down_mapinfo("%d", gNumCalls.floor);
    print_debug_top_down_mapinfo("%d", gNumCalls.wall);
    print_debug_top_down_mapinfo("%d", gNumCalls.ceil);

    set_text_array_x_y(-80, 0);

    // listal- List Allocated?, statbg- Static Background?, movebg- Moving Background?
    print_debug_top_down_mapinfo("listal %d", gSurfaceNodesAllocated);
    print_debug_top_down_mapinfo("statbg %d", gNumStaticSurfaces);
    print_debug_top_down_mapinfo("movebg %d", (gSurfacesAllocated - gNumStaticSurfaces));

    gNumCalls.floor = 0;
    gNumCalls.ceil = 0;
    gNumCalls.wall = 0;
}
#endif

/**
 * An unused function that finds and interacts with any type of surface.
 * Perhaps an original implementation of surfaces before they were more specialized.
 */
s32 unused_resolve_floor_or_ceil_collisions(s32 checkCeil, f32 *px, f32 *py, f32 *pz, f32 radius,
                                            struct Surface **psurface, f32 *surfaceHeight) {
    f32 x = *px;
    f32 y = *py;
    f32 z = *pz;

    *psurface = NULL;

    if (checkCeil) {
        *surfaceHeight = find_ceil(x, y, z, psurface);
    } else {
        *surfaceHeight = find_floor(x, y, z, psurface);
    }

    if (*psurface == NULL) {
        return -1;
    }

    f32 nx = (*psurface)->normal.x;
    f32 ny = (*psurface)->normal.y;
    f32 nz = (*psurface)->normal.z;
    f32 oo = (*psurface)->originOffset;

    f32 offset = absf((nx * x) + (ny * y) + (nz * z) + oo);

    // Interesting surface interaction that should be surf type independent.
    if (offset < radius) {
        offset = (radius - offset);
        *px += (nx * offset);
        *py += (ny * offset);
        *pz += (nz * offset);

        return 1;
    }

    return 0;
}
