#ifndef SURFACE_LOAD_H
#define SURFACE_LOAD_H

#include <PR/ultratypes.h>

#include "surface_collision.h"
#include "surface_terrains.h"
#include "types.h"

#define SURFACE_VERTICAL_BUFFER 5

#define NORMAL_FLOOR_THRESHOLD 0.01f
#define NORMAL_CEIL_THRESHOLD -NORMAL_FLOOR_THRESHOLD

/**
 * The size of the dynamic surface pool, in bytes.
 */
#define DYNAMIC_SURFACE_POOL_SIZE 0x8000

struct SurfaceNode {
    struct SurfaceNode *next;
    struct Surface *surface;
};

enum SpatialPartitions {
    SPATIAL_PARTITION_FLOORS,
    SPATIAL_PARTITION_CEILS,
    SPATIAL_PARTITION_WALLS,
    SPATIAL_PARTITION_WATER,
    NUM_SPATIAL_PARTITIONS
};

// The ship and its sliding box keep their vertical model faces in wall queries
// throughout the rocking animation. Contact still uses the transformed plane.
s32 surface_preserves_local_walls(const struct Object *object);

static inline s32 surface_local_wall_flag(const TerrainData *vertices, const TerrainData *face) {
    const TerrainData *a = vertices + face[0] * 3;
    const TerrainData *b = vertices + face[1] * 3;
    const TerrainData *c = vertices + face[2] * 3;
    // A wall has no XZ area in the untransformed mesh.
    return (s64) (b[0] - a[0]) * (c[2] - a[2]) == (s64) (b[2] - a[2]) * (c[0] - a[0])
               ? SURFACE_FLAG_KEEP_LOCAL_WALL
               : SURFACE_FLAGS_NONE;
}

typedef struct SurfaceNode *SpatialPartitionCell[NUM_SPATIAL_PARTITIONS];

extern SpatialPartitionCell gStaticSurfacePartition[NUM_CELLS][NUM_CELLS];
extern SpatialPartitionCell gDynamicSurfacePartition[NUM_CELLS][NUM_CELLS];
// Set after both dynamic wall and floor lists have been checked for emptiness.
extern u8 gEmptyDynamicWallFloorCells[NUM_CELLS][NUM_CELLS];
#if defined(TARGET_N64) && defined(ALL_SURFACES_HAVE_FORCE) && NUM_CELLS <= 32                         \
    && !defined(VISUAL_DEBUG) && !defined(VANILLA_DEBUG) && !DYNAMIC_SURFACE_INDEX
#define ROCKING_SHIP_LAZY_COLLISION 1
extern u32 gRockingShipPendingRows[NUM_CELLS];
void materialize_rocking_ship_cell(s32 x, s32 z);

static ALWAYS_INLINE void prepare_rocking_ship_cell(s32 x, s32 z) {
    if (gRockingShipPendingRows[z] & (1u << x)) {
        materialize_rocking_ship_cell(x, z);
    }
}
#endif

// Changes whenever static collision is rebuilt or appended to.
extern u32 gStaticSurfaceGeneration;
extern u8 gStaticObjectFloorCells[NUM_CELLS][NUM_CELLS];
extern void *gCurrStaticSurfacePool;
extern void *gDynamicSurfacePool;
extern void *gCurrStaticSurfacePoolEnd;
extern void *gDynamicSurfacePoolEnd;
extern u32 gTotalStaticSurfaceData;

// Drop pool-owned wall metadata before area reclamation or late static publication.
void invalidate_static_wall_height_index(void);
void alloc_surface_pools(void);
void release_level_collision_caches(void);
#ifdef NO_SEGMENTED_MEMORY
u32 get_area_terrain_size(TerrainData *data);
#endif
void load_area_terrain(s32 index, TerrainData *data, RoomData *surfaceRooms, MacroObject *macroObjects);
enum WaterCellClassification {
    WATER_CELL_COMPLEX = -1,
    WATER_CELL_DRY = 0,
    WATER_CELL_UNIFORM = 1,
};
// A non-NULL height is written only for a uniform cell, using the current box height.
// With no height output, callers use the result to distinguish dry from possible water.
s32 classify_water_cell(s32 x, s32 z, s32 *height);
void clear_dynamic_surfaces(void);
void load_object_collision_model(void);
void load_object_static_model(void);

// Large persistent meshes share the native metadata, grid and profiling counters.
// Return the camera-collision flag mask, or SURFACE_FLAGS_NONE.
s32 surf_has_no_cam_collision(s32 surfaceType);
// Merge an ordered caller-owned chain into the live cell; links may be rewritten.
void publish_dynamic_surface_cell(s32 cellX, s32 cellZ, s32 partition, struct SurfaceNode *head);
// Count persistent faces and their grid references in the current frame's totals.
void record_persistent_surface_counts(u32 surfaces, u32 nodes);

#endif // SURFACE_LOAD_H
