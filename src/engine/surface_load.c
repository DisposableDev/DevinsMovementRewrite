#include <PR/ultratypes.h>
#include <string.h>

#include "sm64.h"
#include "game/collision_profile.h"
#include "game/ingame_menu.h"
#include "graph_node.h"
#include "behavior_script.h"
#include "behavior_data.h"
#include "debugger/assert.h"
#include "level_table.h"
#include "game/memory.h"
#include "game/object_helpers.h"
#include "game/macro_special_objects.h"
#include "surface_collision.h"
#include "math_util.h"
#include "game/mario.h"
#include "game/camera.h"
#include "game/level_update.h"
#include "game/object_list_processor.h"
#include "game/object_platform_motion.h"
#include "surface_load.h"
#include "persistent_surfaces.h"
#include "surface_query.h"
#include "game/puppyprint.h"
#include "game/debug.h"

#include "config.h"

/**
 * Partitions for course and object surfaces. The arrays represent
 * the 16x16 cells that each level is split into.
 */
SpatialPartitionCell gStaticSurfacePartition[NUM_CELLS][NUM_CELLS];
SpatialPartitionCell gDynamicSurfacePartition[NUM_CELLS][NUM_CELLS];
u8 gEmptyDynamicWallFloorCells[NUM_CELLS][NUM_CELLS];
u32 gStaticSurfaceGeneration;
#if COMPACT_STATIC_SURFACE_LISTS
struct CompactStaticSurfaceLists gCompactStaticSurfaceLists;
static s32 sBuildingCompactTerrain;
static u32 sCompactTerrainSurfaceCapacity;
#endif
// Set only when an object-owned floor is inserted into the static partition.
u8 gStaticObjectFloorCells[NUM_CELLS][NUM_CELLS];
#if STATIC_WALL_HEIGHT_GROUPS
struct StaticWallHeightIndex gStaticWallHeightIndex;
#endif
#if STATIC_SURFACE_INDEX
struct StaticSurfaceIndex gStaticSurfaceIndex;
#endif
#if DYNAMIC_SURFACE_INDEX
struct DynamicSurfaceIndex gDynamicSurfaceIndex = { .generation = 1 };
static union {
    struct Surface *alignment;
    u8 bytes[DYNAMIC_SURFACE_INDEX_BYTES];
} sDynamicSurfaceIndexData;
#endif
static u16 sWaterCellUniformRegion[NUM_CELLS][NUM_CELLS];
static s32 sWaterCellMapReady;

#if ROCKING_SHIP_LAZY_COLLISION
#define ROCKING_SHIP_VERTICES 79
#define ROCKING_SHIP_FACES 140
#define ROCKING_SHIP_COLUMNS 4
u32 gRockingShipPendingRows[NUM_CELLS];

struct RockingShipCollision {
    struct Object *object;
    TerrainData *faces;
    Vec3t world[ROCKING_SHIP_VERTICES];
    struct Surface *reserved;
    uintptr_t nativeAfter;
    u8 built[ROCKING_SHIP_FACES];
    s32 pending;
};

struct RockingShipColumns {
    const TerrainData *faces;
    s16 x[ROCKING_SHIP_VERTICES];
    u8 wallFlags[ROCKING_SHIP_FACES];
    s32 first;
    s32 last;
    struct {
        u8 face[ROCKING_SHIP_FACES];
        u8 count;
    } column[ROCKING_SHIP_COLUMNS];
};

static struct RockingShipCache {
    struct RockingShipCollision mesh;
    struct RockingShipColumns columns;
} *sRockingShipCache;

// Keep the state observed by ordinary loaders independent of the optional cache.
static struct Surface *sRockingShipDestination;
static s32 sRockingShipInserting;

static void reset_rocking_ship_cells(void) {
    if (sRockingShipCache != NULL) {
        if (sRockingShipCache->mesh.pending) {
            bzero(gRockingShipPendingRows, sizeof(gRockingShipPendingRows));
            sRockingShipCache->mesh.pending = FALSE;
        }
        sRockingShipCache->mesh.object = NULL;
    }
}
#endif

// Survive terrain replacement until the next ordinary dynamic-floor cleanup.
static s32 sDynamicFloorReferencesPending;

// Environmental boxes store ID, min X/Z, max X/Z and height; IDs below 50 are water.
#define ENVIRONMENT_REGION_RECORD_SIZE 6
#define ENVIRONMENT_REGION_WATER_ID_LIMIT 50

// Resolve dry/uniform/complex status from one cell calculation. Heights remain
// live in the environment record because water boxes may move vertically.
s32 classify_water_cell(s32 x, s32 z, s32 *height) {
    if (!sWaterCellMapReady || is_outside_level_bounds(x, z)) {
        return WATER_CELL_COMPLEX;
    }

    s32 cellX = GET_CELL_COORD(x);
    s32 cellZ = GET_CELL_COORD(z);
    u16 regionIndex = sWaterCellUniformRegion[cellZ][cellX];
    if (regionIndex == 0) {
        return WATER_CELL_DRY;
    }
    if (regionIndex == 0xFFFF || gEnvironmentRegions == NULL) {
        return WATER_CELL_COMPLEX;
    }

    if (height == NULL) {
        return WATER_CELL_UNIFORM;
    }
    TerrainData *region =
        gEnvironmentRegions + 1 + ((regionIndex - 1) * ENVIRONMENT_REGION_RECORD_SIZE);
    s32 minX = cellX * CELL_SIZE - LEVEL_BOUNDARY_MAX;
    s32 minZ = cellZ * CELL_SIZE - LEVEL_BOUNDARY_MAX;
    s32 maxX = minX + CELL_SIZE - 1;
    s32 maxZ = minZ + CELL_SIZE - 1;
    if (region[0] >= ENVIRONMENT_REGION_WATER_ID_LIMIT || region[1] >= minX || region[2] >= minZ
        || region[3] <= maxX || region[4] <= maxZ) {
        return WATER_CELL_COMPLEX;
    }

    *height = region[5];
    return WATER_CELL_UNIFORM;
}

static void build_water_cell_map(void) {
    TerrainData *region = gEnvironmentRegions;

    for (s32 cellZ = 0; cellZ < NUM_CELLS; cellZ++) {
        for (s32 cellX = 0; cellX < NUM_CELLS; cellX++) {
#if COMPACT_STATIC_SURFACE_LISTS
            sWaterCellUniformRegion[cellZ][cellX] =
                surface_query_cell_is_empty(cellX, cellZ, SPATIAL_PARTITION_WATER, SURFACE_QUERY_STATIC)
                    ? 0
                    : 0xFFFF;
#else
            sWaterCellUniformRegion[cellZ][cellX] =
                gStaticSurfacePartition[cellZ][cellX][SPATIAL_PARTITION_WATER] != NULL ? 0xFFFF : 0;
#endif
        }
    }

    if (region != NULL) {
        s32 numRegions = *region++;

        for (s32 i = 0; i < numRegions; i++, region += ENVIRONMENT_REGION_RECORD_SIZE) {
            // Water box heights can move, but their X/Z bounds do not.
            if (region[0] >= ENVIRONMENT_REGION_WATER_ID_LIMIT) {
                continue;
            }

            for (s32 cellZ = 0; cellZ < NUM_CELLS; cellZ++) {
                s32 minZ = cellZ * CELL_SIZE - LEVEL_BOUNDARY_MAX;
                s32 maxZ = minZ + CELL_SIZE - 1;
                if (region[4] < minZ || region[2] > maxZ) {
                    continue;
                }

                for (s32 cellX = 0; cellX < NUM_CELLS; cellX++) {
                    s32 minX = cellX * CELL_SIZE - LEVEL_BOUNDARY_MAX;
                    s32 maxX = minX + CELL_SIZE - 1;
                    // Include box edges: find_water_level and the shadow lookup
                    // use different inclusive/strict edge rules.
                    if (region[3] >= minX && region[1] <= maxX) {
                        s32 regionIndex = i + 1;
                        s32 coversCell = region[1] < minX && region[3] > maxX && region[2] < minZ
                                         && region[4] > maxZ;
                        if (sWaterCellUniformRegion[cellZ][cellX] == 0 && coversCell
                            && regionIndex < 0xFFFF) {
                            sWaterCellUniformRegion[cellZ][cellX] = regionIndex;
                        } else {
                            sWaterCellUniformRegion[cellZ][cellX] = 0xFFFF;
                        }
                    }
                }
            }
        }
    }

    sWaterCellMapReady = TRUE;
}

struct CellCoords {
    u8 z;
    u8 x;
    u8 partition;
};
// Sixteen slots cover a 4x4-cell footprint. Other cells reuse these slots
// and fall back to the ordered scan when their list is not remembered.
struct DynamicWallTail {
    struct SurfaceNode **list;
    struct SurfaceNode *tail;
};
static struct DynamicWallTail sDynamicWallTails[16];

// Each occupied cell can have a separate list for every surface partition.
struct CellCoords sCellsUsed[NUM_CELLS * NUM_SPATIAL_PARTITIONS];
u16 sNumCellsUsed;
u8 sClearAllCells;

/**
 * Pools of data that can contain either surface nodes or surfaces.
 * The static surface pool is resized to be exactly the amount of memory needed for the level geometry.
 * The dynamic surface pool is set at a fixed length and cleared every frame.
 */
void *gCurrStaticSurfacePool;
void *gDynamicSurfacePool;

/**
 * The end of the data currently allocated to the surface pools.
 */
void *gCurrStaticSurfacePoolEnd;
void *gDynamicSurfacePoolEnd;
static uintptr_t sStaticSurfacePoolLimit;

/**
 * The amount of data currently allocated to static surfaces.
 */
u32 gTotalStaticSurfaceData;

#if STATIC_SURFACE_INDEX || DYNAMIC_SURFACE_INDEX
static ALWAYS_INLINE void extend_surface_query_bounds(struct SurfaceQueryBounds *bounds,
                                                      struct Surface *surface, s32 initialize) {
    for (s32 axis = 0; axis < 3; axis++) {
        s16 low = axis == 1 ? surface->lowerY
                            : MIN(surface->vertex1[axis],
                                  MIN(surface->vertex2[axis], surface->vertex3[axis]));
        s16 high = axis == 1 ? surface->upperY
                             : MAX(surface->vertex1[axis],
                                   MAX(surface->vertex2[axis], surface->vertex3[axis]));
        if (initialize) {
            bounds->minimum[axis] = low;
            bounds->maximum[axis] = high;
        } else {
            bounds->minimum[axis] = MIN(bounds->minimum[axis], low);
            bounds->maximum[axis] = MAX(bounds->maximum[axis], high);
        }
    }
}
#endif

#if DYNAMIC_SURFACE_INDEX
// Publication makes every previously obtained cursor obsolete. No index storage
// is recycled between publications, including when a different cell is queried.
void invalidate_dynamic_surface_index(void) {
    if (!gDynamicSurfaceIndex.active) {
        return;
    }
    gDynamicSurfaceIndex.active = FALSE;
    gDynamicSurfaceIndex.used = 0;
    gDynamicSurfaceIndex.generation++;
    if (gDynamicSurfaceIndex.generation == 0) {
        bzero(gDynamicSurfaceIndex.cells, sizeof(gDynamicSurfaceIndex.cells));
        gDynamicSurfaceIndex.generation = 1;
    }
}

void build_dynamic_surface_index_cell(struct DynamicSurfaceIndexCell *cell, struct SurfaceNode *head) {
    u32 start = ALIGN(gDynamicSurfaceIndex.used, sizeof(struct Surface *));
    u32 capacity = (DYNAMIC_SURFACE_INDEX_BYTES - start) / sizeof(struct Surface *);
    u32 count = 0;
    // Cache failed/sparse attempts until publication; never consume arena space.
    cell->count = -1;
    for (struct SurfaceNode *node = head; node != NULL; node = node->next) {
        if (count == capacity) {
            return;
        }
        count++;
    }
    if (count < STATIC_SURFACE_GROUP_SIZE) {
        return;
    }
    u32 groupCount = (count + STATIC_SURFACE_GROUP_SIZE - 1) / STATIC_SURFACE_GROUP_SIZE;
    u32 bytes = count * sizeof(struct Surface *) + groupCount * sizeof(struct SurfaceQueryBounds);
    if (bytes > DYNAMIC_SURFACE_INDEX_BYTES - start) {
        return;
    }
    struct Surface **surfaces = (struct Surface **) (sDynamicSurfaceIndexData.bytes + start);
    struct SurfaceQueryBounds *bounds = (struct SurfaceQueryBounds *) (surfaces + count);
    u32 offset = 0;
    for (struct SurfaceNode *node = head; node != NULL; node = node->next) {
        surfaces[offset] = node->surface;
        extend_surface_query_bounds(&bounds[offset / STATIC_SURFACE_GROUP_SIZE], node->surface,
                                    offset % STATIC_SURFACE_GROUP_SIZE == 0);
        offset++;
    }
    gDynamicSurfaceIndex.used = start + bytes;
    cell->surfaces = surfaces;
    cell->bounds = bounds;
    cell->count = count;
}
#endif

#if STATIC_SURFACE_INDEX
// Append the index to the terrain's own pool before it is shrunk. Retain the
// original lists for diagnostics, late static additions and low-memory fallback.
static void build_static_surface_index(u32 poolCapacity) {
    u32 used = (uintptr_t) gCurrStaticSurfacePoolEnd - (uintptr_t) gCurrStaticSurfacePool;
    u32 offsetBytes = ALIGN((NUM_CELLS * NUM_CELLS * NUM_SPATIAL_PARTITIONS + 1) * sizeof(u32),
                            sizeof(struct Surface *));
    gStaticSurfaceIndex.offsets = NULL;
    if (used > poolCapacity || offsetBytes > poolCapacity - used) {
        return;
    }

    u32 capacity = (poolCapacity - used - offsetBytes) / sizeof(struct Surface *);
    u32 count = 0;
    for (s32 z = 0; z < NUM_CELLS; z++) {
        for (s32 x = 0; x < NUM_CELLS; x++) {
            for (s32 partition = 0; partition < NUM_SPATIAL_PARTITIONS; partition++) {
                for (struct SurfaceNode *node = gStaticSurfacePartition[z][x][partition]; node != NULL;
                     node = node->next) {
                    if (count == capacity) {
                        return;
                    }
                    count++;
                }
            }
        }
    }

    u32 groupCount = (count + STATIC_SURFACE_GROUP_SIZE - 1) / STATIC_SURFACE_GROUP_SIZE;
    u32 boundsBytes = groupCount * sizeof(struct SurfaceQueryBounds);
    if (boundsBytes > poolCapacity - used - offsetBytes - count * sizeof(struct Surface *)) {
        return;
    }

    u32 *offsets = gCurrStaticSurfacePoolEnd;
    struct Surface **surfaces = (struct Surface **) ((u8 *) offsets + offsetBytes);
    struct SurfaceQueryBounds *bounds = (struct SurfaceQueryBounds *) (surfaces + count);
    u32 cell = 0;
    count = 0;
    for (s32 z = 0; z < NUM_CELLS; z++) {
        for (s32 x = 0; x < NUM_CELLS; x++) {
            for (s32 partition = 0; partition < NUM_SPATIAL_PARTITIONS; partition++) {
                offsets[cell++] = count;
                for (struct SurfaceNode *node = gStaticSurfacePartition[z][x][partition]; node != NULL;
                     node = node->next) {
                    struct Surface *surface = node->surface;
                    struct SurfaceQueryBounds *group = &bounds[count / STATIC_SURFACE_GROUP_SIZE];
                    extend_surface_query_bounds(group, surface, count % STATIC_SURFACE_GROUP_SIZE == 0);
                    surfaces[count++] = surface;
                }
            }
        }
    }
    offsets[cell] = count;
    gCurrStaticSurfacePoolEnd = (u8 *) bounds + boundsBytes;
    // Publish only after cell offsets, references and group bounds are complete.
    gStaticSurfaceIndex.surfaces = surfaces;
    gStaticSurfaceIndex.bounds = bounds;
    gStaticSurfaceIndex.generation = gStaticSurfaceGeneration;
    gStaticSurfaceIndex.offsets = offsets;
}

// Terrain temporarily owns the entire free pool. Keep room for a pause image,
// the wall height index and 32 KiB of later area allocations before packing.
#define STATIC_SURFACE_INDEX_RESERVE                                                                   \
    (SCREEN_WIDTH * SCREEN_HEIGHT * sizeof(u16) + STATIC_WALL_HEIGHT_MAX_BYTES + 0x8000)

static void index_area_terrain(u32 poolCapacity) {
#if COMPACT_STATIC_SURFACE_LISTS
    if (gCompactStaticSurfaceLists.offsets != NULL) {
        return;
    }
#endif
    if (poolCapacity <= STATIC_SURFACE_INDEX_RESERVE) {
        return;
    }
    poolCapacity -= STATIC_SURFACE_INDEX_RESERVE;

    // Only pack a grid if at least one list can skip a whole aligned group,
    // regardless of how far through a group the previous cell ended.
    for (s32 z = 0; z < NUM_CELLS; z++) {
        for (s32 x = 0; x < NUM_CELLS; x++) {
            for (s32 partition = 0; partition < NUM_SPATIAL_PARTITIONS; partition++) {
                u32 count = 0;
                for (struct SurfaceNode *node = gStaticSurfacePartition[z][x][partition]; node != NULL;
                     node = node->next) {
                    count++;
                    if (count == 2 * STATIC_SURFACE_GROUP_SIZE) {
                        build_static_surface_index(poolCapacity);
                        return;
                    }
                }
            }
        }
    }
}
#endif

// Publication is cleared before the terrain pool can be reused. Late static
// additions keep live linked scans until the next complete terrain load.
void invalidate_static_wall_height_index(void) {
#if STATIC_WALL_HEIGHT_GROUPS
#if STATIC_SURFACE_INDEX
    gWallBands = NULL;
#endif
    gStaticWallHeightIndex.cells = NULL;
#endif
}

#if STATIC_WALL_HEIGHT_GROUPS
static struct SurfaceQueryIterator static_wall_height_list(s32 x, s32 z) {
#if COMPACT_STATIC_SURFACE_LISTS
    if (gCompactStaticSurfaceLists.offsets != NULL) {
        return surface_query_cell(x, z, SPATIAL_PARTITION_WALLS, SURFACE_QUERY_STATIC);
    }
#endif
    return surface_query_list(gStaticSurfacePartition[z][x][SPATIAL_PARTITION_WALLS]);
}

// Lists whose groups all overlap at one height seldom help movement there.
// Index only lists with disjoint group ranges, preserving the cheap live scan
// for dense single-height geometry as well as short lists.
static u32 static_wall_height_list_group_count(struct SurfaceQueryIterator list) {
#if COMPACT_STATIC_SURFACE_LISTS
    // Compact terrain groups store index cursors. Any linked object walls in
    // such an area require the ordinary scan, even in an empty terrain cell.
    if (gCompactStaticSurfaceLists.offsets != NULL && list.next.node != NULL) {
        return 0;
    }
#endif
    u32 nodes = 0, groups = 0;
    s32 minimumUpperY = 32767, maximumLowerY = -32768;
    while (!surface_query_is_empty(list)) {
        s32 lowerY = 32767, upperY = -32768;
        for (s32 i = 0; i < STATIC_WALL_HEIGHT_GROUP_SIZE; i++) {
            struct Surface *surface = surface_query_next(&list);
            if (surface == NULL) {
                break;
            }
            lowerY = MIN(lowerY, surface->lowerY);
            upperY = MAX(upperY, surface->upperY);
            nodes++;
        }
        minimumUpperY = MIN(minimumUpperY, upperY);
        maximumLowerY = MAX(maximumLowerY, lowerY);
        groups++;
    }
    return nodes >= STATIC_WALL_HEIGHT_MIN_NODES && maximumLowerY > minimumUpperY ? groups : 0;
}

#if STATIC_SURFACE_INDEX
struct StaticWallBands *gWallBands;

// Reuse the packed terrain order. Count intersections first so a cell that exceeds
// the pool or reference budget can fall back without publishing a partial list.
static s32 build_wall_bands(u32 capacity, u32 poolStart) {
    u32 *offsets = gStaticSurfaceIndex.offsets;
    if (offsets == NULL || gStaticSurfaceIndex.generation != gStaticSurfaceGeneration) {
        return FALSE;
    }
    if (poolStart > capacity || sizeof(struct StaticWallBands) > capacity - poolStart) {
        return FALSE;
    }
    struct StaticWallBands *bands = (void *) ((u8 *) gCurrStaticSurfacePool + poolStart);
    u32 limit = MIN((capacity - poolStart - sizeof(*bands)) / sizeof(struct Surface *),
                    STATIC_WALL_BAND_MAX_REFS);
    u32 rows = 0, count = 0;
    for (s32 i = 0; i < NUM_CELLS * NUM_CELLS; i++) {
        u32 idx = i * NUM_SPATIAL_PARTITIONS + SPATIAL_PARTITION_WALLS;
        u32 start = offsets[idx], end = offsets[idx + 1];
        bands->id[i] = 0;
        if (end - start < STATIC_WALL_BAND_MIN_NODES || end - start > 0xFFFF
            || rows == STATIC_WALL_BAND_MAX_CELLS) {
            continue;
        }
        u16 *row = bands->offset[rows];
        for (s32 b = 0; b < STATIC_WALL_BAND_COUNT; b++) {
            row[b] = 0;
        }
        for (u32 k = start; k < end; k++) {
            struct Surface *s = gStaticSurfaceIndex.surfaces[k];
            s32 lo = MAX((s->lowerY + STATIC_WALL_BAND_LIMIT) >> STATIC_WALL_BAND_SHIFT, 0);
            s32 hi = MIN((s->upperY + STATIC_WALL_BAND_LIMIT) >> STATIC_WALL_BAND_SHIFT,
                         STATIC_WALL_BAND_COUNT - 1);
            for (s32 b = lo; b <= hi; b++) {
                row[b]++;
            }
        }
        u32 total = count;
        for (s32 b = 0; b < STATIC_WALL_BAND_COUNT; b++) {
            total += row[b];
            if (total > limit) {
                break;
            }
            row[b] = total;
        }
        if (total > limit) {
            continue;
        }
        count = total;
        // Backfill each span from its exclusive end. Push order affects the final X/Z.
        for (u32 k = end; k > start; k--) {
            struct Surface *s = gStaticSurfaceIndex.surfaces[k - 1];
            s32 lo = MAX((s->lowerY + STATIC_WALL_BAND_LIMIT) >> STATIC_WALL_BAND_SHIFT, 0);
            s32 hi = MIN((s->upperY + STATIC_WALL_BAND_LIMIT) >> STATIC_WALL_BAND_SHIFT,
                         STATIC_WALL_BAND_COUNT - 1);
            for (s32 b = lo; b <= hi; b++) {
                bands->refs[--row[b]] = s;
            }
        }
        row[STATIC_WALL_BAND_COUNT] = count;
        bands->id[i] = ++rows;
    }
    if (!rows) {
        return FALSE;
    }
    gCurrStaticSurfacePoolEnd = bands->refs + count;
    gWallBands = bands;
    return TRUE;
}

#endif

// Use the existing height groups if no dense cells qualify or the packed index is absent.
static void build_static_wall_height_index(u32 poolCapacity) {
    u32 groupCount = 0;
    u32 cellBytes = NUM_CELLS * NUM_CELLS * sizeof(struct StaticWallHeightCell);
    u32 used = (uintptr_t) gCurrStaticSurfacePoolEnd - (uintptr_t) gCurrStaticSurfacePool;
    u32 start = ALIGN(used, sizeof(struct SurfaceNode *));
    invalidate_static_wall_height_index();
#if STATIC_SURFACE_INDEX
    if (build_wall_bands(poolCapacity, start)) {
        return;
    }
#endif
    if (cellBytes >= STATIC_WALL_HEIGHT_MAX_BYTES) {
        return;
    }

    for (s32 z = 0; z < NUM_CELLS; z++) {
        for (s32 x = 0; x < NUM_CELLS; x++) {
            groupCount += static_wall_height_list_group_count(static_wall_height_list(x, z));
            if (groupCount
                > (STATIC_WALL_HEIGHT_MAX_BYTES - cellBytes) / sizeof(struct StaticWallHeightGroup)) {
                return;
            }
        }
    }
    u32 bytes = cellBytes + groupCount * sizeof(struct StaticWallHeightGroup);
    if (groupCount == 0 || start > poolCapacity || bytes > poolCapacity - start) {
        return;
    }

    struct StaticWallHeightCell *cells = (void *) ((u8 *) gCurrStaticSurfacePool + start);
    struct StaticWallHeightGroup *groups = (void *) ((u8 *) cells + cellBytes);
    groupCount = 0;
    for (s32 z = 0; z < NUM_CELLS; z++) {
        for (s32 x = 0; x < NUM_CELLS; x++) {
            struct StaticWallHeightCell *cell = &cells[z * NUM_CELLS + x];
            struct SurfaceQueryIterator list = static_wall_height_list(x, z);
            cell->start = groupCount;
            cell->count = 0;
            if (static_wall_height_list_group_count(list) == 0) {
                continue;
            }
            while (!surface_query_is_empty(list)) {
                struct StaticWallHeightGroup *group = &groups[groupCount++];
#if COMPACT_STATIC_SURFACE_LISTS
                if (list.compactNext != list.compactEnd) {
                    group->firstCompact = list.compactNext;
                } else
#endif
                {
                    group->first = list.next.node;
                }
                group->lowerY = 32767;
                group->upperY = -32768;
                group->count = 0;
                for (s32 i = 0; i < STATIC_WALL_HEIGHT_GROUP_SIZE; i++) {
                    struct Surface *surface = surface_query_next(&list);
                    if (surface == NULL) {
                        break;
                    }
                    group->lowerY = MIN(group->lowerY, surface->lowerY);
                    group->upperY = MAX(group->upperY, surface->upperY);
                    group->count++;
                }
                cell->count++;
            }
        }
    }
    gCurrStaticSurfacePoolEnd = (u8 *) gCurrStaticSurfacePool + start + bytes;
    gStaticWallHeightIndex.groups = groups;
    gStaticWallHeightIndex.generation = gStaticSurfaceGeneration;
    gStaticWallHeightIndex.cells = cells;
}
#endif

static ALWAYS_INLINE u32 reserve_static_surface_pool(void) {
    u32 available = main_pool_available();
    u32 capacity = available > 0x10 ? available - 0x10 : 0;
    gCurrStaticSurfacePool = main_pool_alloc(capacity, MEMORY_POOL_LEFT);
    if (gCurrStaticSurfacePool == NULL) {
        main_pool_report_exhaustion("Reserve static collision pool", 0x10);
        error("Unable to reserve static collision pool");
    }
    gCurrStaticSurfacePoolEnd = gCurrStaticSurfacePool;
    sStaticSurfacePoolLimit = (uintptr_t) gCurrStaticSurfacePool + capacity;
    return capacity;
}

// Surfaces and list nodes share a cursor. Check each allocation before publishing it.
static ALWAYS_INLINE void *alloc_surface_space(u32 dynamic, u32 size) {
    void **poolEnd = dynamic ? &gDynamicSurfacePoolEnd : &gCurrStaticSurfacePoolEnd;
    uintptr_t limit =
        dynamic ? (uintptr_t) gDynamicSurfacePool + DYNAMIC_SURFACE_POOL_SIZE : sStaticSurfacePoolLimit;
    void *block = *poolEnd;
    uintptr_t next = (uintptr_t) block + size;
    if (next > limit) {
        if (!dynamic) {
            main_pool_report_exhaustion("Build static collision", size);
        }
        error(dynamic ? "Dynamic collision pool exhausted" : "Static collision pool exhausted");
    }
    *poolEnd = (void *) next;
    return block;
}

static struct SurfaceNode *alloc_surface_node(u32 dynamic) {
    struct SurfaceNode *node = alloc_surface_space(dynamic, sizeof(*node));
    gSurfaceNodesAllocated++;
#if COLLISION_PROFILING
    if (dynamic) {
        COLLISION_PROFILE_COUNT(COLLISION_PROFILE_DYNAMIC_NODES);
    }
#endif

    node->next = NULL;

    return node;
}

static struct Surface *alloc_surface(u32 dynamic) {
    struct Surface *surface = alloc_surface_space(dynamic, sizeof(*surface));
    gSurfacesAllocated++;
#if COLLISION_PROFILING
    if (dynamic) {
        COLLISION_PROFILE_COUNT(COLLISION_PROFILE_DYNAMIC_SURFACES);
    }
#endif

    surface->type = SURFACE_DEFAULT;
    surface->force = 0;
    surface->flags = SURFACE_FLAGS_NONE;
    surface->room = 0;
    surface->object = NULL;

    return surface;
}

static ALWAYS_INLINE s32 surface_partition(const struct Surface *surface) {
    if (SURFACE_IS_NEW_WATER(surface->type)) {
        return SPATIAL_PARTITION_WATER;
    }
    if (!(surface->flags & SURFACE_FLAG_KEEP_LOCAL_WALL)) {
        if (surface->normal.y > NORMAL_FLOOR_THRESHOLD) {
            return SPATIAL_PARTITION_FLOORS;
        }
        if (surface->normal.y < NORMAL_CEIL_THRESHOLD) {
            return SPATIAL_PARTITION_CEILS;
        }
    }
    return SPATIAL_PARTITION_WALLS;
}

/**
 * Add a surface to the correct cell list of surfaces.
 * @param dynamic Determines whether the surface is static or dynamic
 * @param cellX The X position of the cell in which the surface resides
 * @param cellZ The Z position of the cell in which the surface resides
 * @param surface The surface to add
 */
static void add_surface_to_cell(s32 dynamic, s32 cellX, s32 cellZ, struct Surface *surface) {
    struct SurfaceNode **list;
    struct DynamicWallTail *wallTail = NULL;
    s32 priority;
    s32 listIndex = surface_partition(surface);
    s32 sortDir = listIndex == SPATIAL_PARTITION_WALLS   ? 0
                  : listIndex == SPATIAL_PARTITION_CEILS ? -1
                                                         : 1;
    s32 surfacePriority = surface->upperY * sortDir;

    struct SurfaceNode *newNode = alloc_surface_node(dynamic);
    newNode->surface = surface;

    if (dynamic) {
        list = &gDynamicSurfacePartition[cellZ][cellX][listIndex];
        if (*list == NULL) {
            // A nonempty wall or floor list already rules out a proof.
            gEmptyDynamicWallFloorCells[cellZ][cellX] = FALSE;
            if (sNumCellsUsed < sizeof(sCellsUsed) / sizeof(sCellsUsed[0])) {
                sCellsUsed[sNumCellsUsed].z = cellZ;
                sCellsUsed[sNumCellsUsed].x = cellX;
                sCellsUsed[sNumCellsUsed].partition = listIndex;
                sNumCellsUsed++;
            } else {
                sClearAllCells = TRUE;
            }
        }
    } else {
        list = &gStaticSurfacePartition[cellZ][cellX][listIndex];
        if (listIndex == SPATIAL_PARTITION_FLOORS && surface->object != NULL) {
            gStaticObjectFloorCells[cellZ][cellX] = TRUE;
        }
        // Static object collision can be added after the terrain map is built.
        if (sWaterCellMapReady && listIndex == SPATIAL_PARTITION_WATER) {
            sWaterCellUniformRegion[cellZ][cellX] = 0xFFFF;
        }
    }

#if ROCKING_SHIP_LAZY_COLLISION
    if (dynamic && sRockingShipInserting) {
        // The reserved surface addresses mark the ship's original publication
        // order. Preserve equal-height and wall ordering across native objects.
        while (*list != NULL) {
            struct Surface *existing = (*list)->surface;
            priority = existing->upperY * sortDir;
            uintptr_t address = (uintptr_t) existing;
            if (priority < surfacePriority
                || (priority == surfacePriority && address >= sRockingShipCache->mesh.nativeAfter
                    && address < (uintptr_t) gDynamicSurfacePoolEnd)) {
                break;
            }
            list = &(*list)->next;
        }
        newNode->next = *list;
        *list = newNode;
        return;
    }
#endif

    if (dynamic && listIndex == SPATIAL_PARTITION_WALLS) {
        wallTail = &sDynamicWallTails[(cellX & 3) | ((cellZ & 3) << 2)];
        // Persistent publication can append after this tail in the same frame.
        if (wallTail->list == list && wallTail->tail->next == NULL) {
            wallTail->tail->next = newNode;
            wallTail->tail = newNode;
            return;
        }
    }

    if (*list == NULL) {
        if (wallTail != NULL) {
            wallTail->list = list;
            wallTail->tail = newNode;
        }
        *list = newNode;
        return;
    }

    struct SurfaceNode *curNode = *list;

    // Check if surface should be placed at the beginning of the list.
    priority = curNode->surface->upperY * sortDir;
    if (surfacePriority > priority) {
        *list = newNode;
        newNode->next = curNode;
        return;
    }

    // Loop until we find the appropriate place for the surface in the list.
    while (curNode->next != NULL) {
        priority = curNode->next->surface->upperY * sortDir;

        if (surfacePriority > priority) {
            break;
        }

        curNode = curNode->next;
    }

    newNode->next = curNode->next;
    curNode->next = newNode;
    if (wallTail != NULL) {
        wallTail->list = list;
        wallTail->tail = newNode;
    }
}

void record_persistent_surface_counts(u32 surfaces, u32 nodes) {
    if (surfaces != 0) {
        sDynamicFloorReferencesPending = TRUE;
    }
    gSurfacesAllocated += surfaces;
    gSurfaceNodesAllocated += nodes;
#if COLLISION_PROFILING
    COLLISION_PROFILE_ADD(COLLISION_PROFILE_DYNAMIC_SURFACES, surfaces);
    COLLISION_PROFILE_ADD(COLLISION_PROFILE_DYNAMIC_NODES, nodes);
#endif
}

void publish_dynamic_surface_cell(s32 cellX, s32 cellZ, s32 partition, struct SurfaceNode *head) {
#if ROCKING_SHIP_LAZY_COLLISION
    // Publish earlier ship faces before a later owner merges into this cell.
    prepare_rocking_ship_cell(cellX, cellZ);
#endif
#if DYNAMIC_SURFACE_INDEX
    if (gDynamicSurfaceIndex.active) {
        invalidate_dynamic_surface_index();
    }
#endif
    struct SurfaceNode **list = &gDynamicSurfacePartition[cellZ][cellX][partition];
    if (*list == NULL) {
        gEmptyDynamicWallFloorCells[cellZ][cellX] = FALSE;
        if (sNumCellsUsed < sizeof(sCellsUsed) / sizeof(sCellsUsed[0])) {
            sCellsUsed[sNumCellsUsed].z = cellZ;
            sCellsUsed[sNumCellsUsed].x = cellX;
            sCellsUsed[sNumCellsUsed].partition = partition;
            sNumCellsUsed++;
        } else {
            sClearAllCells = TRUE;
        }
    }
    s32 direction = partition == SPATIAL_PARTITION_CEILS ? -1 : 1;
    if (partition == SPATIAL_PARTITION_WALLS) {
        direction = 0;
    }
    // Both lists are ordered. Existing faces win ties, just as repeated insertion did.
    while (*list != NULL && head != NULL) {
        if ((*list)->surface->upperY * direction >= head->surface->upperY * direction) {
            list = &(*list)->next;
        } else {
            struct SurfaceNode *next = head->next;
            head->next = *list;
            *list = head;
            list = &head->next;
            head = next;
        }
    }
    if (head != NULL) {
        *list = head;
    }
}

/**
 * Every level is split into CELL_SIZE * CELL_SIZE cells of surfaces (to limit computing
 * time). This function determines the lower cell for a given x/z position.
 * @param coord The coordinate to test
 */
static s32 lower_cell_index(s32 coord) {
    // Move from range [-LEVEL_BOUNDARY_MAX, LEVEL_BOUNDARY_MAX) to [0, 2 * LEVEL_BOUNDARY_MAX)
    coord += LEVEL_BOUNDARY_MAX;
    if (coord < 0) {
        coord = 0;
    }

    // [0, NUM_CELLS)
    s32 index = coord / CELL_SIZE;

    // Potentially > NUM_CELLS - 1, but since the upper index is <= NUM_CELLS - 1, not exploitable
    return MAX(0, index);
}

/**
 * Every level is split into CELL_SIZE * CELL_SIZE cells of surfaces (to limit computing
 * time). This function determines the upper cell for a given x/z position.
 * @param coord The coordinate to test
 */
static s32 upper_cell_index(s32 coord) {
    // Move from range [-LEVEL_BOUNDARY_MAX, LEVEL_BOUNDARY_MAX) to [0, 2 * LEVEL_BOUNDARY_MAX)
    coord += LEVEL_BOUNDARY_MAX;
    if (coord < 0) {
        coord = 0;
    }

    // [0, NUM_CELLS)
    s32 index = coord / CELL_SIZE;

    // Potentially < 0, but since lower index is >= 0, not exploitable
    return MIN((NUM_CELLS - 1), index);
}

// Preserve the shared integer extrema rules without out-of-line loader calls.
static ALWAYS_INLINE void surface_min_max_3i(s32 a, s32 b, s32 c, s32 *min, s32 *max) {
    if (b < a) {
        *max = a;
        *min = b;
    } else {
        *min = a;
        *max = b;
    }
    if (c < *min) {
        *min = c;
    }
    if (c > *max) {
        *max = c;
    }
}

static ALWAYS_INLINE void surface_min_max_3s(s16 a, s16 b, s16 c, s16 *min, s16 *max) {
    if (b < a) {
        *max = a;
        *min = b;
    } else {
        *min = a;
        *max = b;
    }
    if (c < *min) {
        *min = c;
    }
    if (c > *max) {
        *max = c;
    }
}

struct SurfaceCellRange {
    s32 minX, maxX, minZ, maxZ;
};

static ALWAYS_INLINE struct SurfaceCellRange surface_cell_range(const struct Surface *surface) {
    s32 minX, maxX, minZ, maxZ;
    surface_min_max_3i(surface->vertex1[0], surface->vertex2[0], surface->vertex3[0], &minX, &maxX);
    surface_min_max_3i(surface->vertex1[2], surface->vertex2[2], surface->vertex3[2], &minZ, &maxZ);

    return (struct SurfaceCellRange){
        lower_cell_index(minX),
        upper_cell_index(maxX),
        lower_cell_index(minZ),
        upper_cell_index(maxZ),
    };
}

// Publish a surface to each cell its bounds intersect.
static void add_surface(struct Surface *surface, s32 dynamic) {
#if DYNAMIC_SURFACE_INDEX
    if (dynamic && gDynamicSurfaceIndex.active) {
        invalidate_dynamic_surface_index();
    }
#endif

    struct SurfaceCellRange cells = surface_cell_range(surface);
    for (s32 cellZ = cells.minZ; cellZ <= cells.maxZ; cellZ++) {
        for (s32 cellX = cells.minX; cellX <= cells.maxX; cellX++) {
            add_surface_to_cell(dynamic, cellX, cellZ, surface);
        }
    }
}

#if COMPACT_STATIC_SURFACE_LISTS
static s32 should_compact_static_surface_lists(s32 level, s32 area) {
    switch (level) {
        case LEVEL_PHYSICS_LAB:
        case LEVEL_HMC:
        case LEVEL_BBH:
        case LEVEL_CASTLE:
        case LEVEL_BOB:
        case LEVEL_CASTLE_GROUNDS:
            return TRUE;
        case LEVEL_WF:
            return !STATIC_SURFACE_INDEX;
        case LEVEL_TTM:
            return area == 1;
        default:
            return FALSE;
    }
}

// The surface records stay stable for the life of the terrain. Each two-byte
// reference replaces a pointer and next link, without changing Surface users.
static s32 build_compact_static_surface_lists(u32 capacity) {
    const u32 cellLists = NUM_CELLS * NUM_CELLS * NUM_SPATIAL_PARTITIONS;
    const u32 offsetsBytes = (cellLists + 1) * sizeof(u16);
    struct Surface *surfaces = gCurrStaticSurfacePool;
    u32 size = (u8 *) gCurrStaticSurfacePoolEnd - (u8 *) surfaces;
    if (gSurfacesAllocated > 0xFFFF || size > capacity || offsetsBytes > capacity - size) {
        return FALSE;
    }

    u16 *offsets = gCurrStaticSurfacePoolEnd;
    u16 *indices = offsets + cellLists + 1;
    u32 references = 0;
    bzero(offsets, offsetsBytes);
    for (s32 id = 0; id < gSurfacesAllocated; id++) {
        const struct Surface *surface = &surfaces[id];
        struct SurfaceCellRange cells = surface_cell_range(surface);
        s32 partition = surface_partition(surface);
        for (s32 z = cells.minZ; z <= cells.maxZ; z++) {
            for (s32 x = cells.minX; x <= cells.maxX; x++) {
                if (++references > 0xFFFF) {
                    return FALSE;
                }
                offsets[surface_cell_list_index(x, z, partition) + 1]++;
            }
        }
    }
    if (references * sizeof(u16) > capacity - size - offsetsBytes) {
        return FALSE;
    }

    for (u32 cell = 0; cell < cellLists; cell++) {
        offsets[cell + 1] += offsets[cell];
    }
    for (s32 id = 0; id < gSurfacesAllocated; id++) {
        const struct Surface *surface = &surfaces[id];
        struct SurfaceCellRange cells = surface_cell_range(surface);
        s32 partition = surface_partition(surface);
        for (s32 z = cells.minZ; z <= cells.maxZ; z++) {
            for (s32 x = cells.minX; x <= cells.maxX; x++) {
                s32 cell = surface_cell_list_index(x, z, partition);
                indices[offsets[cell]++] = id;
            }
        }
    }
    // The insertion cursors ended at the next cell's offset. Restore the starts.
    for (u32 cell = cellLists; cell > 0; cell--) {
        offsets[cell] = offsets[cell - 1];
    }
    offsets[0] = 0;
    for (u32 cell = 0; cell < cellLists; cell++) {
        s32 direction = surface_sort_direction(cell % NUM_SPATIAL_PARTITIONS);
        if (direction == 0) {
            continue;
        }
        for (u32 i = offsets[cell] + 1; i < offsets[cell + 1]; i++) {
            u16 id = indices[i];
            s32 priority = surfaces[id].upperY * direction;
            u32 j = i;
            while (j > offsets[cell] && surfaces[indices[j - 1]].upperY * direction < priority) {
                indices[j] = indices[j - 1];
                j--;
            }
            indices[j] = id;
        }
    }

    gCurrStaticSurfacePoolEnd = indices + references;
    gCompactStaticSurfaceLists = (struct CompactStaticSurfaceLists){ surfaces, offsets, indices };
    gSurfaceNodesAllocated += references;
    return TRUE;
}

// Restore the native lists if a selected terrain exceeds the compact limits.
// The compact builder leaves the pool end at the surface records on failure.
static s32 build_linked_static_surface_lists(u32 capacity) {
    struct Surface *surfaces = gCurrStaticSurfacePool;
    u32 size = (u8 *) gCurrStaticSurfacePoolEnd - (u8 *) surfaces;
    u32 references = 0;
    if (size > capacity) {
        return FALSE;
    }
    u32 maxReferences = (capacity - size) / sizeof(struct SurfaceNode);

    for (s32 id = 0; id < gSurfacesAllocated; id++) {
        struct SurfaceCellRange cells = surface_cell_range(&surfaces[id]);
        u32 cellCount = (cells.maxX - cells.minX + 1) * (cells.maxZ - cells.minZ + 1);
        if (references > maxReferences || cellCount > maxReferences - references) {
            return FALSE;
        }
        references += cellCount;
    }

    gCompactStaticSurfaceLists.offsets = NULL;
    gCurrStaticSurfacePoolEnd = (u8 *) surfaces + size;
    gSurfaceNodesAllocated = 0;
    for (s32 id = 0; id < gSurfacesAllocated; id++) {
        add_surface(&surfaces[id], FALSE);
    }
    return TRUE;
}
#endif

/**
 * Initializes a Surface struct using the given vertex data
 * @param vertexData The raw data containing vertex positions
 * @param vertexIndices Helper which tells positions in vertexData to start reading vertices
 * @param dynamic If the surface belongs to an object or not
 */
static struct Surface *read_surface_data(TerrainData *vertexData, TerrainData **vertexIndices,
                                         u32 dynamic) {
    Vec3t v[3];
    Vec3f n;
    Vec3t offset;
    s16 min, max;

    vec3_scale_dest(offset, (*vertexIndices), 3);

    vec3s_copy(v[0], (vertexData + offset[0]));
    vec3s_copy(v[1], (vertexData + offset[1]));
    vec3s_copy(v[2], (vertexData + offset[2]));

    find_vector_perpendicular_to_plane(n, v[0], v[1], v[2]);

    f32 mag = (sqr(n[0]) + sqr(n[1]) + sqr(n[2]));
    // This will never need to be run for custom levels because Fast64 does this step before exporting.
    // assert(mag >= NEAR_ZERO, "Denorm tri was found.");
#ifdef ENABLE_VANILLA_LEVEL_SPECIFIC_CHECKS
    if (mag < NEAR_ZERO) {
        return NULL;
    }
#endif
    mag = 1.0f / sqrtf(mag);
    vec3_scale(n, mag);

    struct Surface *surface;
#if ROCKING_SHIP_LAZY_COLLISION
    if (sRockingShipDestination != NULL) {
        surface = sRockingShipDestination;
        gSurfacesAllocated++;
#if COLLISION_PROFILING
        COLLISION_PROFILE_COUNT(COLLISION_PROFILE_DYNAMIC_SURFACES);
#endif
    } else
#endif
    {
        surface = alloc_surface(dynamic);
    }

    vec3s_copy(surface->vertex1, v[0]);
    vec3s_copy(surface->vertex2, v[1]);
    vec3s_copy(surface->vertex3, v[2]);

    surface->normal.x = n[0];
    surface->normal.y = n[1];
    surface->normal.z = n[2];

    surface->originOffset = -vec3_dot(n, v[0]);

    surface_min_max_3s(v[0][1], v[1][1], v[2][1], &min, &max);
    surface->lowerY = (min - SURFACE_VERTICAL_BUFFER);
    surface->upperY = (max + SURFACE_VERTICAL_BUFFER);

    return surface;
}

#ifndef ALL_SURFACES_HAVE_FORCE
/**
 * Returns whether a surface has exertion/moves Mario
 * based on the surface type.
 */
static s32 surface_has_force(s32 surfaceType) {
    s32 hasForce = FALSE;

    switch (surfaceType) {
        case SURFACE_0004: // Unused
        case SURFACE_FLOWING_WATER:
        case SURFACE_DEEP_MOVING_QUICKSAND:
        case SURFACE_SHALLOW_MOVING_QUICKSAND:
        case SURFACE_MOVING_QUICKSAND:
        case SURFACE_HORIZONTAL_WIND:
        case SURFACE_INSTANT_MOVING_QUICKSAND:
            hasForce = TRUE;
            break;

        default:
            break;
    }
    return hasForce;
}
#endif

/**
 * Returns whether a surface should have the
 * SURFACE_FLAG_NO_CAM_COLLISION flag.
 */
s32 surf_has_no_cam_collision(s32 surfaceType) {
    s32 flags = SURFACE_FLAGS_NONE;

    switch (surfaceType) {
        case SURFACE_NO_CAM_COLLISION:
        case SURFACE_NON_INTERACTIVE_BOUNDARY:
        case SURFACE_NO_CAM_COL_VERY_SLIPPERY:
        case SURFACE_SWITCH:
            flags = SURFACE_FLAG_NO_CAM_COLLISION;
            break;

        default:
            break;
    }

    return flags;
}

// With an exact up normal the height is -originOffset. Keep the full plane
// calculation at zero, where the signs of the products can affect the result.
static ALWAYS_INLINE s32 static_floor_has_fixed_height(const struct Surface *surface) {
    return surface->normal.y == 1.0f && surface->normal.x == 0.0f && surface->normal.z == 0.0f
           && surface->originOffset != 0.0f;
}

/**
 * Load in the surfaces for a given surface type. This includes setting the flags,
 * exertion, and room.
 */
static void load_static_surfaces(TerrainData **data, TerrainData *vertexData, s32 surfaceType,
                                 RoomData **surfaceRooms) {
    s32 i;
    struct Surface *surface;
    RoomData room = 0;
#ifndef ALL_SURFACES_HAVE_FORCE
    s16 hasForce = surface_has_force(surfaceType);
#endif
    s32 flags = surf_has_no_cam_collision(surfaceType);

    s32 numSurfaces = *(*data)++;

#if COMPACT_STATIC_SURFACE_LISTS
    if (sBuildingCompactTerrain) {
        aggressf((u32) gSurfacesAllocated <= sCompactTerrainSurfaceCapacity
                     && (u32) numSurfaces <= sCompactTerrainSurfaceCapacity - gSurfacesAllocated,
                 "Compact terrain surfaces exceed available memory");
    }
#endif
    for (i = 0; i < numSurfaces; i++) {
        if (*surfaceRooms != NULL) {
            room = *(*surfaceRooms)++;
        }

        surface = read_surface_data(vertexData, data, FALSE);
        if (surface != NULL) {
            surface->room = room;
            surface->type = surfaceType;
            surface->flags = flags;
            if (static_floor_has_fixed_height(surface)) {
                surface->flags |= SURFACE_FLAG_FIXED_HEIGHT;
            }

#ifdef ALL_SURFACES_HAVE_FORCE
            surface->force = *(*data + 3);
#else
            if (hasForce) {
                surface->force = *(*data + 3);
            } else {
                surface->force = 0;
            }
#endif

#if COMPACT_STATIC_SURFACE_LISTS
            if (!sBuildingCompactTerrain) {
                add_surface(surface, FALSE);
            }
#else
            add_surface(surface, FALSE);
#endif
        }

#ifdef ALL_SURFACES_HAVE_FORCE
        *data += 4;
#else
        *data += 3;
        if (hasForce) {
            (*data)++;
        }
#endif
    }
}

/**
 * Read the data for vertices for reference by triangles.
 */
static TerrainData *read_vertex_data(TerrainData **data) {
    s32 numVertices = *(*data)++;

    TerrainData *vertexData = *data;
    *data += 3 * numVertices;

    return vertexData;
}

/**
 * Loads in special environmental regions, such as water, poison gas, and JRB fog.
 */
static void load_environmental_regions(TerrainData **data) {
    s32 i;

    gEnvironmentRegions = *data;
    s32 numRegions = *(*data)++;

    for (i = 0; i < numRegions; i++) {
        *data += 5;
        gEnvironmentLevels[i] = *(*data)++;
    }
}

/**
 * Allocate the dynamic surface pool for object collision.
 */
void alloc_surface_pools(void) {
#if DYNAMIC_SURFACE_INDEX
    invalidate_dynamic_surface_index();
    gDynamicSurfaceIndex.enabled = FALSE;
#endif
    gDynamicSurfacePool = main_pool_alloc(DYNAMIC_SURFACE_POOL_SIZE, MEMORY_POOL_LEFT);
    if (gDynamicSurfacePool == NULL) {
        main_pool_report_exhaustion("Create dynamic collision pool", DYNAMIC_SURFACE_POOL_SIZE);
        error("Unable to allocate dynamic collision pool");
    }
    gDynamicSurfacePoolEnd = gDynamicSurfacePool;

    persistent_surfaces_prepare_level(gCurrLevelNum);
#if ROCKING_SHIP_LAZY_COLLISION
    if (gCurrLevelNum == LEVEL_JRB) {
        sRockingShipCache = main_pool_alloc(sizeof(*sRockingShipCache), MEMORY_POOL_LEFT);
        if (sRockingShipCache != NULL) {
            bzero(sRockingShipCache, sizeof(*sRockingShipCache));
        }
    }
#endif

    gCCMEnteredSlide = FALSE;
    reset_red_coins_collected();
}

void release_level_collision_caches(void) {
#if COMPACT_STATIC_SURFACE_LISTS
    gCompactStaticSurfaceLists.offsets = NULL;
#endif
    persistent_surfaces_release_level();
#if ROCKING_SHIP_LAZY_COLLISION
    reset_rocking_ship_cells();
    sRockingShipCache = NULL;
#endif
}

#ifdef NO_SEGMENTED_MEMORY
/**
 * Get the size of the terrain data, to get the correct size when copying later.
 */
u32 get_area_terrain_size(TerrainData *data) {
    TerrainData *startPos = data;
    s32 end = FALSE;
    TerrainData terrainLoadType;
    s32 numVertices;
    s32 numRegions;
    s32 numSurfaces;
#ifndef ALL_SURFACES_HAVE_FORCE
    TerrainData hasForce;
#endif

    while (!end) {
        terrainLoadType = *data++;

        switch (terrainLoadType) {
            case TERRAIN_LOAD_VERTICES:
                numVertices = *data++;
                data += 3 * numVertices;
                break;

            case TERRAIN_LOAD_OBJECTS:
                data += get_special_objects_size(data);
                break;

            case TERRAIN_LOAD_ENVIRONMENT:
                numRegions = *data++;
                data += 6 * numRegions;
                break;

            case TERRAIN_LOAD_CONTINUE:
                continue;

            case TERRAIN_LOAD_END:
                end = TRUE;
                break;

            default:
                numSurfaces = *data++;
#ifdef ALL_SURFACES_HAVE_FORCE
                data += 4 * numSurfaces;
#else
                hasForce = surface_has_force(terrainLoadType);
                data += (3 + hasForce) * numSurfaces;
#endif
                break;
        }
    }

    return data - startPos;
}
#endif

/**
 * Process the level file, loading in vertices, surfaces, some objects, and environmental
 * boxes (water, gas, JRB fog).
 */
void load_area_terrain(s32 index, TerrainData *data, RoomData *surfaceRooms, s16 *macroObjects) {
    PUPPYPRINT_GET_COLLISION_SNAPSHOT();
    s32 terrainLoadType;
    TerrainData *vertexData = NULL;
    u32 surfacePoolData;

#if COMPACT_STATIC_SURFACE_LISTS
    gCompactStaticSurfaceLists.offsets = NULL;
    sBuildingCompactTerrain = should_compact_static_surface_lists(gCurrLevelNum, index);
#endif
    // Drop pool-owned metadata before replacement terrain can reuse its storage.
    persistent_surfaces_reset();
#if ROCKING_SHIP_LAZY_COLLISION
    reset_rocking_ship_cells();
    if (sRockingShipCache != NULL) {
        sRockingShipCache->columns.faces = NULL;
    }
#endif

    invalidate_static_wall_height_index();
    gStaticSurfaceGeneration++;
#if DYNAMIC_SURFACE_INDEX
    invalidate_dynamic_surface_index();
    // Dynamic lists qualify independently by query frequency, length and arena space.
    gDynamicSurfaceIndex.enabled = TRUE;
#endif
#if STATIC_SURFACE_INDEX
    gStaticSurfaceIndex.offsets = NULL;
#endif
    // Initialize the data for this.
    sWaterCellMapReady = FALSE;
    gEnvironmentRegions = NULL;
    gSurfaceNodesAllocated = 0;
    gSurfacesAllocated = 0;
    bzero(sDynamicWallTails, sizeof(sDynamicWallTails));
    bzero(&sCellsUsed, sizeof(sCellsUsed));
    sNumCellsUsed = 0;
    // Spawn-time floor queries precede the first object update. No list from
    // the previous area's pool may remain reachable, including during time stop.
    bzero(gDynamicSurfacePartition, sizeof(gDynamicSurfacePartition));
    bzero(gEmptyDynamicWallFloorCells, sizeof(gEmptyDynamicWallFloorCells));
    sClearAllCells = FALSE;

    // Clear the static (level) surface partitions for new use.
    bzero(gStaticSurfacePartition, sizeof(gStaticSurfacePartition));
    bzero(gStaticObjectFloorCells, sizeof(gStaticObjectFloorCells));
    gTotalStaticSurfaceData = 0;

    // Initialise a new surface pool for this block of static surface data
    u32 surfacePoolCapacity = reserve_static_surface_pool();
#if COMPACT_STATIC_SURFACE_LISTS
    if (sBuildingCompactTerrain) {
        sCompactTerrainSurfaceCapacity = surfacePoolCapacity / sizeof(struct Surface);
    }
#endif

    // A while loop iterating through each section of the level data. Sections of data
    // are prefixed by a terrain "type." This type is reused for surfaces as the surface
    // type.
    while (TRUE) {
        terrainLoadType = *data++;

        if (TERRAIN_LOAD_IS_SURFACE_TYPE_LOW(terrainLoadType)) {
            load_static_surfaces(&data, vertexData, terrainLoadType, &surfaceRooms);
        } else if (terrainLoadType == TERRAIN_LOAD_VERTICES) {
            vertexData = read_vertex_data(&data);
        } else if (terrainLoadType == TERRAIN_LOAD_OBJECTS) {
            spawn_special_objects(index, &data);
        } else if (terrainLoadType == TERRAIN_LOAD_ENVIRONMENT) {
            load_environmental_regions(&data);
        } else if (terrainLoadType == TERRAIN_LOAD_CONTINUE) {
            continue;
        } else if (terrainLoadType == TERRAIN_LOAD_END) {
            break;
        } else if (TERRAIN_LOAD_IS_SURFACE_TYPE_HIGH(terrainLoadType)) {
            load_static_surfaces(&data, vertexData, terrainLoadType, &surfaceRooms);
            continue;
        }
    }

#if COMPACT_STATIC_SURFACE_LISTS
    if (sBuildingCompactTerrain) {
        sBuildingCompactTerrain = FALSE;
        s32 built = build_compact_static_surface_lists(surfacePoolCapacity);
        if (!built) {
            built = build_linked_static_surface_lists(surfacePoolCapacity);
            aggressf(built, "Static collision lists exceed available memory");
        }
    }
#endif
    build_water_cell_map();

    if (macroObjects != NULL && *macroObjects != -1) {
        // If the first macro object presetID is within the range [0, 29].
        // Generally an early spawning method, every object is in BBH (the first level).
        if (0 <= *macroObjects && *macroObjects < 30) {
            spawn_macro_objects_hardcoded(index, macroObjects);
        }
        // A more general version that can spawn more objects.
        else {
            spawn_macro_objects(index, macroObjects);
        }
    }

#if STATIC_SURFACE_INDEX
    index_area_terrain(surfacePoolCapacity);
#endif
#if STATIC_WALL_HEIGHT_GROUPS
    build_static_wall_height_index(surfacePoolCapacity);
#endif
    surfacePoolData = (uintptr_t) gCurrStaticSurfacePoolEnd - (uintptr_t) gCurrStaticSurfacePool;
    gTotalStaticSurfaceData += surfacePoolData;
    main_pool_realloc(gCurrStaticSurfacePool, surfacePoolData);

    gNumStaticSurfaceNodes = gSurfaceNodesAllocated;
    gNumStaticSurfaces = gSurfacesAllocated;
    profiler_collision_update(first);
}

/**
 * If not in time stop, clear the surface partitions.
 */
void clear_dynamic_surfaces(void) {
    PUPPYPRINT_GET_COLLISION_SNAPSHOT();
    if (!(gTimeStopState & TIME_STOP_ACTIVE)) {
#if ROCKING_SHIP_LAZY_COLLISION
        reset_rocking_ship_cells();
#endif
#if DYNAMIC_SURFACE_INDEX
        invalidate_dynamic_surface_index();
#endif
        bzero(sDynamicWallTails, sizeof(sDynamicWallTails));
        if (sDynamicFloorReferencesPending) {
            clear_dynamic_surface_references();
            sDynamicFloorReferencesPending = FALSE;
        }

        gSurfacesAllocated = gNumStaticSurfaces;
        gSurfaceNodesAllocated = gNumStaticSurfaceNodes;
        gDynamicSurfacePoolEnd = gDynamicSurfacePool;
        if (sClearAllCells) {
            bzero(gDynamicSurfacePartition, sizeof(gDynamicSurfacePartition));
        } else {
            for (u32 i = 0; i < sNumCellsUsed; i++) {
                gDynamicSurfacePartition[sCellsUsed[i].z][sCellsUsed[i].x][sCellsUsed[i].partition] =
                    NULL;
            }
        }
        sNumCellsUsed = 0;
        sClearAllCells = FALSE;
        persistent_surfaces_begin_frame();
    }
#if COLLISION_PROFILING
    COLLISION_PROFILE_ADD(COLLISION_PROFILE_DYNAMIC_CLEAR_TICKS, osGetCount() - first);
#endif
    profiler_collision_update(first);
}

static s32 transform_dorrie_collision_vertices(Mat4 transform, TerrainData *vertices,
                                               TerrainData *vertexData, s32 numVertices) {
    // Preserve the ordinary transform for tilted or vertically scaled poses.
    if (transform[0][1] != 0.0f || transform[2][1] != 0.0f || transform[1][0] != 0.0f
        || transform[1][2] != 0.0f || transform[1][1] != 1.0f) {
        return FALSE;
    }
    while (numVertices--) {
        PUPPYPRINT_ADD_COUNTER(gPuppyCallCounter.matrix);
        // Match the original integer rotation before adding translation.
        vertexData[0] = transform[0][0] * vertices[0] + transform[2][0] * vertices[2];
        vertexData[1] = vertices[1];
        vertexData[2] = transform[0][2] * vertices[0] + transform[2][2] * vertices[2];
        vec3_add(vertexData, transform[3]);
        vertices += 3;
        vertexData += 3;
    }
    return TRUE;
}

#if ROCKING_SHIP_LAZY_COLLISION
static s32 transform_pitch_collision_vertices(Mat4 transform, TerrainData *vertices,
                                              TerrainData *vertexData, s32 numVertices) {
    if (transform[0][0] != 1.0f || transform[0][1] != 0.0f || transform[0][2] != 0.0f
        || transform[1][0] != 0.0f || transform[2][0] != 0.0f) {
        return FALSE;
    }
    while (numVertices--) {
        f32 y = vertices[1];
        f32 z = vertices[2];
        PUPPYPRINT_ADD_COUNTER(gPuppyCallCounter.matrix);
        vertexData[0] = vertices[0];
        vertexData[1] = transform[1][1] * y + transform[2][1] * z;
        vertexData[2] = transform[1][2] * y + transform[2][2] * z;
        vec3_add(vertexData, transform[3]);
        vertices += 3;
        vertexData += 3;
    }
    return TRUE;
}
#endif

/**
 * Applies an object's transformation to the object's vertices.
 */
void transform_object_vertices(TerrainData **data, TerrainData *vertexData) {
    Mat4 *objectTransform = &o->transform;

    register s32 numVertices = *(*data)++;

    register TerrainData *vertices = *data;

    if (o->header.gfx.throwMatrix == NULL) {
        o->header.gfx.throwMatrix = objectTransform;
        obj_build_transform_from_pos_and_angle(o, O_POS_INDEX, O_FACE_ANGLE_INDEX);
    }

    Mat4 transform;
    mtxf_scale_vec3f(transform, *objectTransform, o->header.gfx.scale);

    if (o->behavior == segmented_to_virtual(bhvDorrie)
        && transform_dorrie_collision_vertices(transform, vertices, vertexData, numVertices)) {
        *data = vertices + numVertices * 3;
        return;
    }

#if ROCKING_SHIP_LAZY_COLLISION
    if (sRockingShipCache != NULL && vertexData == &sRockingShipCache->mesh.world[0][0]
        && transform_pitch_collision_vertices(transform, vertices, vertexData, numVertices)) {
        *data = vertices + numVertices * 3;
        return;
    }
#endif

    // Go through all vertices, rotating and translating them to transform the object.
    Vec3f pos;
    while (numVertices--) {
        vec3s_to_vec3f(pos, vertices);
        vertices += 3;

        //! No bounds check on vertex data
        linear_mtxf_mul_vec3_and_translate(transform, vertexData, pos);

        vertexData += 3;
    }

    *data = vertices;
}

s32 surface_preserves_local_walls(const struct Object *object) {
    return object->behavior == segmented_to_virtual(bhvInSunkenShip3)
           || object->behavior == segmented_to_virtual(bhvJrbSlidingBox);
}

/**
 * Load in the surfaces for the o. This includes setting the flags, exertion, and room.
 */
void load_object_surfaces(TerrainData **data, TerrainData *vertexData, u32 dynamic) {
    s32 i;

    s32 surfaceType = *(*data)++;
    s32 numSurfaces = *(*data)++;

    if (dynamic && numSurfaces > 0) {
        sDynamicFloorReferencesPending = TRUE;
    }

#ifndef ALL_SURFACES_HAVE_FORCE
    TerrainData hasForce = surface_has_force(surfaceType);
#endif

    s32 flags = surf_has_no_cam_collision(surfaceType) | (dynamic ? SURFACE_FLAG_DYNAMIC : 0);
    const TerrainData *localVertices =
        dynamic && surface_preserves_local_walls(o) ? (const TerrainData *) o->collisionData + 2 : NULL;

    // The DDD warp is initially loaded at the origin and moved to the proper
    // position in paintings.c and doesn't update its room, so set it here.
    RoomData room = (o->behavior == segmented_to_virtual(bhvDddWarp)) ? 5 : 0;

    for (i = 0; i < numSurfaces; i++) {
        struct Surface *surface = read_surface_data(vertexData, data, dynamic);

        if (surface != NULL) {
            surface->object = o;
            surface->type = surfaceType;

#ifdef ALL_SURFACES_HAVE_FORCE
            surface->force = *(*data + 3);
#else
            if (hasForce) {
                surface->force = *(*data + 3);
            } else {
                surface->force = 0;
            }
#endif

            surface->flags |= flags;
            if (localVertices != NULL) {
                surface->flags |= surface_local_wall_flag(localVertices, *data);
            }
            surface->room = room;
            add_surface(surface, dynamic);
        }

#ifdef ALL_SURFACES_HAVE_FORCE
        *data += 4;
#else
        if (hasForce) {
            *data += 4;
        } else {
            *data += 3;
        }
#endif
    }
}

#ifdef AUTO_COLLISION_DISTANCE
static void get_optimal_coll_dist(struct Object *obj) {
    register f32 thisVertDist, maxDist = 0.0f;
    Vec3f v;
    TerrainData *collisionData = o->collisionData;
    obj->oFlags |= OBJ_FLAG_DONT_CALC_COLL_DIST;
    collisionData++;
    register u32 vertsLeft = *(collisionData)++;
    while (vertsLeft) {
        vec3_prod(v, collisionData, obj->header.gfx.scale);
        thisVertDist = vec3_sumsq(v);
        if (thisVertDist > maxDist) {
            maxDist = thisVertDist;
        }
        collisionData += 3;
        vertsLeft--;
    }
    obj->oCollisionDistance = (sqrtf(maxDist) + 100.0f);
}
#endif

#if ROCKING_SHIP_LAZY_COLLISION
static void cache_rocking_ship_columns(const TerrainData *faces, const TerrainData *localVertices,
                                       s32 first, s32 last) {
    struct RockingShipColumns *columns = &sRockingShipCache->columns;
    Vec3t *world = sRockingShipCache->mesh.world;
    s32 same = columns->faces == faces;
    if (!same) {
        for (s32 i = 0; i < ROCKING_SHIP_FACES; i++) {
            columns->wallFlags[i] = surface_local_wall_flag(localVertices, faces + i * 4);
        }
    }
    for (s32 i = 0; i < ROCKING_SHIP_VERTICES; i++) {
        s16 x = world[i][0];
        same &= columns->x[i] == x;
        columns->x[i] = x;
    }
    if (same) {
        return;
    }
    columns->faces = faces;
    columns->first = first;
    columns->last = last;
    if (last - first >= ROCKING_SHIP_COLUMNS) {
        return;
    }
    for (s32 x = first; x <= last; x++) {
        columns->column[x - first].count = 0;
    }
    for (s32 i = 0; i < ROCKING_SHIP_FACES; i++, faces += 4) {
        s32 minX, maxX;
        surface_min_max_3i(world[faces[0]][0], world[faces[1]][0], world[faces[2]][0], &minX, &maxX);
        for (s32 x = lower_cell_index(minX); x <= upper_cell_index(maxX); x++) {
            s32 c = x - first;
            columns->column[c].face[columns->column[c].count++] = i;
        }
    }
}

static s32 stage_rocking_ship_cells(TerrainData *data) {
    // One bounded native mesh and a single default-surface group.
    if (sRockingShipCache == NULL || sRockingShipCache->mesh.object != NULL
        || data[0] != TERRAIN_LOAD_VERTICES || data[1] != ROCKING_SHIP_VERTICES) {
        return FALSE;
    }
    TerrainData *group = data + 2 + ROCKING_SHIP_VERTICES * 3;
    if (group[0] != SURFACE_DEFAULT || group[1] != ROCKING_SHIP_FACES
        || group[2 + ROCKING_SHIP_FACES * 4] != TERRAIN_LOAD_CONTINUE) {
        return FALSE;
    }
    if ((uintptr_t) gDynamicSurfacePoolEnd + sizeof(struct Surface) * ROCKING_SHIP_FACES
        > (uintptr_t) gDynamicSurfacePool + DYNAMIC_SURFACE_POOL_SIZE) {
        return FALSE;
    }

    struct RockingShipCollision *mesh = &sRockingShipCache->mesh;
    const TerrainData *localVertices = data + 2;
    data++;
    transform_object_vertices(&data, &mesh->world[0][0]);
    s32 minX = mesh->world[0][0], maxX = minX;
    s32 minZ = mesh->world[0][2], maxZ = minZ;
    for (s32 i = 1; i < ROCKING_SHIP_VERTICES; i++) {
        s32 x = mesh->world[i][0];
        s32 z = mesh->world[i][2];
        minX = MIN(minX, x);
        maxX = MAX(maxX, x);
        minZ = MIN(minZ, z);
        maxZ = MAX(maxZ, z);
    }
    s32 firstX = lower_cell_index(minX), lastX = upper_cell_index(maxX);
    s32 firstZ = lower_cell_index(minZ), lastZ = upper_cell_index(maxZ);
    if (firstX > lastX || firstZ > lastZ) {
        return FALSE;
    }
    u32 bits = (0xffffffffu >> (31 - lastX)) & (0xffffffffu << firstX);
    for (s32 z = firstZ; z <= lastZ; z++) {
        gRockingShipPendingRows[z] = bits;
        // Pending faces must be materialized before these cells can be proved empty.
        bzero(&gEmptyDynamicWallFloorCells[z][firstX], lastX - firstX + 1);
    }
    bzero(mesh->built, sizeof(mesh->built));

    mesh->object = o;
    mesh->faces = group + 2;
    cache_rocking_ship_columns(mesh->faces, localVertices, firstX, lastX);
    mesh->reserved = gDynamicSurfacePoolEnd;
    gDynamicSurfacePoolEnd = mesh->reserved + ROCKING_SHIP_FACES;
    mesh->nativeAfter = (uintptr_t) gDynamicSurfacePoolEnd;
    mesh->pending = TRUE;
    sDynamicFloorReferencesPending = TRUE;
    return TRUE;
}

void materialize_rocking_ship_cell(s32 x, s32 z) {
    struct RockingShipCollision *mesh = &sRockingShipCache->mesh;
    const struct RockingShipColumns *columns = &sRockingShipCache->columns;
    gRockingShipPendingRows[z] &= ~(1u << x);
    sRockingShipInserting = TRUE;
    s32 column = x - columns->first;
    s32 packed = columns->last - columns->first < ROCKING_SHIP_COLUMNS;
    const u8 *ordinals = packed ? columns->column[column].face : NULL;
    s32 count = packed ? columns->column[column].count : ROCKING_SHIP_FACES;
    for (s32 k = 0; k < count; k++) {
        s32 i = packed ? ordinals[k] : k;
        TerrainData *face = mesh->faces + i * 4;
        const TerrainData *a = mesh->world[face[0]];
        const TerrainData *b = mesh->world[face[1]];
        const TerrainData *c = mesh->world[face[2]];
        s32 minX, maxX, minZ, maxZ;
        if (!packed) {
            surface_min_max_3i(a[0], b[0], c[0], &minX, &maxX);
            if (x < lower_cell_index(minX) || x > upper_cell_index(maxX)) {
                continue;
            }
        }
        surface_min_max_3i(a[2], b[2], c[2], &minZ, &maxZ);
        if (z < lower_cell_index(minZ) || z > upper_cell_index(maxZ)) {
            continue;
        }
        struct Surface *surface = &mesh->reserved[i];
        if (mesh->built[i] == 0) {
            TerrainData *indices = face;
            sRockingShipDestination = surface;
            struct Surface *loaded = read_surface_data(&mesh->world[0][0], &indices, TRUE);
            sRockingShipDestination = NULL;
            if (loaded == NULL) {
                mesh->built[i] = 2;
                continue;
            }
            surface->type = SURFACE_DEFAULT;
            surface->force = face[3];
            surface->flags = SURFACE_FLAG_DYNAMIC | columns->wallFlags[i];
            surface->room = 0;
            surface->object = mesh->object;
            mesh->built[i] = 1;
        }
        if (mesh->built[i] == 1) {
            add_surface_to_cell(TRUE, x, z, surface);
        }
    }
    sRockingShipInserting = FALSE;
}
#endif

static TerrainData sVertexData[600];

/**
 * Transform an object's vertices, reload them, and render the object.
 */
#if BOWSER_STATIONARY_SURFACES && defined(ALL_SURFACES_HAVE_FORCE)
static s32 bowser_platform_only_needs_top(void) {
    return o->behavior == segmented_to_virtual(bhvFallingBowserPlatform)
           && o->oAction == BOWSER_BITS_PLAT_ACT_CHECK && o->oPosX == 0.0f && o->oPosY == 0.0f
           && o->oPosZ == 0.0f && o->oFaceAnglePitch == 0 && o->oFaceAngleYaw == 0
           && o->oFaceAngleRoll == 0 && o->header.gfx.scale[0] == 1.0f && o->header.gfx.scale[1] == 1.0f
           && o->header.gfx.scale[2] == 1.0f && gMarioObject->oPosY >= 307.0f && gMarioState != NULL
           && !(gMarioState->action & ACT_FLAG_AIR) && gMarioState->vel[1] >= 0.0f
           && o->oBitsPlatformBowser != NULL && o->oBitsPlatformBowser->oPosY >= 307.0f
           && o->oBitsPlatformBowser->oHeldState == HELD_FREE
           && o->oBitsPlatformBowser->oAction != BOWSER_ACT_THROWN
           && o->oBitsPlatformBowser->oAction != BOWSER_ACT_HIT_MINE
           && o->oBitsPlatformBowser->oAction != BOWSER_ACT_JUMP_ONTO_STAGE && gCamera != NULL
           && gCamera->pos[1] >= 307.0f && gCamera->focus[1] >= 307.0f;
}

static void load_bowser_platform_top(TerrainData **data, TerrainData *vertices) {
    // The platform mesh is immutable between static-surface generations. Keep
    // the filtered top-face stream so later reloads avoid repeating plane tests.
    static struct {
        u32 generation;
        const TerrainData *mesh;
        TerrainData faces[50];
    } cache[10];
    u32 cacheIndex = o->oBehParams2ndByte - 1;
    if (cacheIndex < 10 && cache[cacheIndex].generation == gStaticSurfaceGeneration
        && cache[cacheIndex].mesh == *data) {
        *data += 2 + (*data)[1] * 4;
        TerrainData *cursor = cache[cacheIndex].faces;
        if (cursor[1] != 0) {
            load_object_surfaces(&cursor, vertices, TRUE);
        }
        return;
    }
    // Shipped pieces have twelve triangles. Keep native floor construction and
    // ordering. Airborne Mario and below-floor cameras retain the full mesh.
    TerrainData filtered[2 + 12 * 4];
    s32 count = (*data)[1];
    if (count > 12 || count < 0) {
        load_object_surfaces(data, vertices, TRUE);
        return;
    }
    filtered[0] = (*data)[0];
    filtered[1] = 0;
    TerrainData *faces = *data + 2;
    for (s32 i = 0; i < count; i++, faces += 4) {
        TerrainData *a = &vertices[faces[0] * 3];
        TerrainData *b = &vertices[faces[1] * 3];
        TerrainData *c = &vertices[faces[2] * 3];
        f32 normalY = (f32) (b[2] - a[2]) * (c[0] - b[0]) - (f32) (b[0] - a[0]) * (c[2] - b[2]);
        if (a[1] == 307 && b[1] == 307 && c[1] == 307 && normalY > 0.0f) {
            memcpy(&filtered[2 + filtered[1] * 4], faces, 4 * sizeof(*faces));
            filtered[1]++;
        }
    }
    if (cacheIndex < 10) {
        cache[cacheIndex].generation = gStaticSurfaceGeneration;
        cache[cacheIndex].mesh = *data;
        memcpy(cache[cacheIndex].faces, filtered, (2 + filtered[1] * 4) * sizeof(*filtered));
    }
    *data += 2 + count * 4;
    if (filtered[1] != 0) {
        TerrainData *cursor = filtered;
        load_object_surfaces(&cursor, vertices, TRUE);
    }
}

#endif

void load_object_collision_model(void) {
    PUPPYPRINT_GET_COLLISION_SNAPSHOT();
    TerrainData *collisionData = o->collisionData;

    Vec3f dist;
    vec3_diff(dist, &o->oPosVec, &gMarioObject->oPosVec);
    f32 sqrLateralDist = sqr(dist[0]) + sqr(dist[2]);

    f32 verticalMarioDiff = gMarioObject->oPosY - o->oPosY;

#ifdef AUTO_COLLISION_DISTANCE
    if (!(o->oFlags & OBJ_FLAG_DONT_CALC_COLL_DIST)) {
        get_optimal_coll_dist(o);
    }
#endif

    // If the object collision is supposed to be loaded more than the
    // drawing distance, extend the drawing range.
    if (o->oCollisionDistance > o->oDrawingDistance) {
        o->oDrawingDistance = o->oCollisionDistance;
    }

    f32 collisionAbove = o->oCollisionDistance + 2000.0f;
    if (o->behavior == segmented_to_virtual(bhvTTCSpinner)) {
        // Distant spinner floors are not needed for contact. Keep the full
        // mesh nearby, padded for body clearance, rotation and this frame's speed.
        collisionAbove = o->oCollisionDistance + 200.0f + absf(gMarioState->vel[1]);
    }

    s32 inColRadius = sqrLateralDist < sqr(o->oCollisionDistance)
                      && (verticalMarioDiff > 0 || verticalMarioDiff > -o->oCollisionDistance)
                      && (verticalMarioDiff < 0 || verticalMarioDiff < collisionAbove);

    // Update if no Time Stop, in range, and in the current room.
    if (!(gTimeStopState & TIME_STOP_ACTIVE)
        && (inColRadius || object_platform_motion_needs_collision(o))
        && !(o->activeFlags & ACTIVE_FLAG_IN_DIFFERENT_ROOM)) {
#if COLLISION_PROFILING
        COLLISION_PROFILE_COUNT(COLLISION_PROFILE_DYNAMIC_MODELS);
#endif
        object_platform_motion_refresh_transform(o);
        s32 persistent = FALSE;
        s32 onlyTop = FALSE;
#if BOWSER_STATIONARY_SURFACES && defined(ALL_SURFACES_HAVE_FORCE)
        onlyTop = bowser_platform_only_needs_top();
#endif
#if DORRIE_STATIONARY_SURFACES && defined(ALL_SURFACES_HAVE_FORCE)
        if (o->behavior == segmented_to_virtual(bhvDorrie)) {
            if (o->header.gfx.throwMatrix == NULL) {
                o->header.gfx.throwMatrix = &o->transform;
                obj_build_transform_from_pos_and_angle(o, O_POS_INDEX, O_FACE_ANGLE_INDEX);
            }
            persistent =
                persistent_surfaces_publish_dorrie(o, collisionData, o->transform, o->header.gfx.scale);
        }
#endif
#if WDW_STATIONARY_SURFACES && defined(ALL_SURFACES_HAVE_FORCE)
        if (gCurrLevelNum == LEVEL_WDW
            && o->behavior == segmented_to_virtual(bhvWdwSquareFloatingPlatform)) {
            if (o->header.gfx.throwMatrix == NULL) {
                o->header.gfx.throwMatrix = &o->transform;
                obj_build_transform_from_pos_and_angle(o, O_POS_INDEX, O_FACE_ANGLE_INDEX);
            }
            persistent = persistent_surfaces_publish_wdw_platform(o, collisionData, o->transform,
                                                                  o->header.gfx.scale);
        }
#endif
#if JRB_STATIONARY_SURFACES && defined(ALL_SURFACES_HAVE_FORCE)
        if (o->behavior == segmented_to_virtual(bhvInSunkenShip)
            || o->behavior == segmented_to_virtual(bhvInSunkenShip2)) {
            if (o->header.gfx.throwMatrix == NULL) {
                o->header.gfx.throwMatrix = &o->transform;
                obj_build_transform_from_pos_and_angle(o, O_POS_INDEX, O_FACE_ANGLE_INDEX);
            }
            persistent = persistent_surfaces_publish_jrb_ship(o, collisionData, o->transform,
                                                              o->header.gfx.scale);
        }
#endif

#if BOWSER_STATIONARY_SURFACES && defined(ALL_SURFACES_HAVE_FORCE)
        if (!onlyTop && o->behavior == segmented_to_virtual(bhvFallingBowserPlatform)) {
            if (o->oAction == BOWSER_BITS_PLAT_ACT_CHECK) {
                if (o->header.gfx.throwMatrix == NULL) {
                    o->header.gfx.throwMatrix = &o->transform;
                    obj_build_transform_from_pos_and_angle(o, O_POS_INDEX, O_FACE_ANGLE_INDEX);
                }
                persistent = persistent_surfaces_publish_bowser_platform(o, collisionData, o->transform,
                                                                         o->header.gfx.scale);
            } else {
                // Falling pieces use native loading and release their waiting-pose slot.
                persistent_surfaces_forget(o);
            }
        }
#endif

#if COMPACT_PLATFORM_SURFACES && defined(ALL_SURFACES_HAVE_FORCE)
        if (!persistent && collisionData[1] == 8 && gCurrLevelNum != LEVEL_WDW
            && o->behavior != segmented_to_virtual(bhvFallingBowserPlatform)
            && o->behavior != segmented_to_virtual(bhvDddWarp)) {
            if (o->header.gfx.throwMatrix == NULL) {
                o->header.gfx.throwMatrix = &o->transform;
                obj_build_transform_from_pos_and_angle(o, O_POS_INDEX, O_FACE_ANGLE_INDEX);
            }
            persistent =
                persistent_surfaces_publish_box(o, collisionData, o->transform, o->header.gfx.scale);
        }
#endif

#if PERSISTENT_DYNAMIC_SURFACES && defined(ALL_SURFACES_HAVE_FORCE)
        // Keep a successful specialized publication; tiny meshes stay native.
        if (!persistent && collisionData[1] >= 64
#if DORRIE_STATIONARY_SURFACES
            && o->behavior != segmented_to_virtual(bhvDorrie)
#endif
        ) {
            if (o->header.gfx.throwMatrix == NULL) {
                o->header.gfx.throwMatrix = &o->transform;
                obj_build_transform_from_pos_and_angle(o, O_POS_INDEX, O_FACE_ANGLE_INDEX);
            }
            Mat4 transform;
            mtxf_scale_vec3f(transform, o->transform, o->header.gfx.scale);
            RoomData room = (o->behavior == segmented_to_virtual(bhvDddWarp)) ? 5 : 0;
            persistent = persistent_surfaces_publish(o, collisionData, transform, room);
        }
#endif
#if ROCKING_SHIP_LAZY_COLLISION
        if (!persistent && o->behavior == segmented_to_virtual(bhvInSunkenShip3)) {
            persistent = stage_rocking_ship_cells(collisionData);
        }
#endif
        if (!persistent) {
            collisionData++;
            transform_object_vertices(&collisionData, sVertexData);

            // TERRAIN_LOAD_CONTINUE acts as an "end" to the terrain data.
            while (*collisionData != TERRAIN_LOAD_CONTINUE) {
#if BOWSER_STATIONARY_SURFACES && defined(ALL_SURFACES_HAVE_FORCE)
                if (onlyTop) {
                    load_bowser_platform_top(&collisionData, sVertexData);
                } else
#endif
                {
                    load_object_surfaces(&collisionData, sVertexData, TRUE);
                }
            }
        }
        object_platform_motion_publish(o);
    }

    f32 marioDist = o->oDistanceToMario;

    // On an object's first frame, the distance is set to 19000.0f.
    // If the distance hasn't been updated, update it now.
    if (marioDist == 19000.0f) {
        marioDist = dist_between_objects(o, gMarioObject);
    }

    COND_BIT((marioDist < cur_obj_drawing_distance(marioDist)), o->header.gfx.node.flags,
             GRAPH_RENDER_ACTIVE);
#if COLLISION_PROFILING
    COLLISION_PROFILE_ADD(COLLISION_PROFILE_DYNAMIC_BUILD_TICKS, osGetCount() - first);
#endif
    profiler_collision_update(first);
}

/**
 * Transform an object's vertices and add them to the static surface pool.
 */
void load_object_static_model(void) {
    PUPPYPRINT_GET_COLLISION_SNAPSHOT();
    TerrainData *collisionData = o->collisionData;
    u32 surfacePoolData;

    invalidate_static_wall_height_index();
    bzero(gEmptyDynamicWallFloorCells, sizeof(gEmptyDynamicWallFloorCells));
    gStaticSurfaceGeneration++;
#if STATIC_SURFACE_INDEX
    // This addition can change any sorted list. Keep using the live linked
    // storage until the next terrain load builds a fresh complete index.
    gStaticSurfaceIndex.offsets = NULL;
#endif
    // Initialise a new surface pool for this block of surface data
    reserve_static_surface_pool();
    gSurfaceNodesAllocated = gNumStaticSurfaceNodes;
    gSurfacesAllocated = gNumStaticSurfaces;

    collisionData++;
    transform_object_vertices(&collisionData, sVertexData);

    // TERRAIN_LOAD_CONTINUE acts as an "end" to the terrain data.
    while (*collisionData != TERRAIN_LOAD_CONTINUE) {
        load_object_surfaces(&collisionData, sVertexData, FALSE);
    }

    surfacePoolData = (uintptr_t) gCurrStaticSurfacePoolEnd - (uintptr_t) gCurrStaticSurfacePool;
    gTotalStaticSurfaceData += surfacePoolData;
    main_pool_realloc(gCurrStaticSurfacePool, surfacePoolData);

    gNumStaticSurfaceNodes = gSurfaceNodesAllocated;
    gNumStaticSurfaces = gSurfacesAllocated;
    profiler_collision_update(first);
}
