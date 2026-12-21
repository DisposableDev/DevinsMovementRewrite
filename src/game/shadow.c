#include <PR/ultratypes.h>
#include <PR/gbi.h>

#include "engine/math_util.h"
#include "engine/surface_collision.h"
#include "behavior_data.h"
#include "object_constants.h"
#include "geo_misc.h"
#include "level_table.h"
#include "memory.h"
#include "level_update.h"
#include "object_list_processor.h"
#include "rendering_graph_node.h"
#include "segment2.h"
#include "shadow.h"
#include "sm64.h"
#include "engine/surface_load.h"
#include "engine/surface_query.h"
#include "game_init.h"
#include "game_options.h"
#include "puppyprint.h"
#ifdef PUPPYPRINT_DEBUG
extern u8 fDebug;
#endif

/**
 * @file shadow.c
 * This file implements a self-contained subsystem used to draw shadows.
 */

/**
 * An array consisting of all the hardcoded rectangle shadows in the game.
 */
static ShadowRectangle sShadowRectangles[2] = {
    { 7.2f, 4.6f, TRUE }, // Spindel
    { 4.0f, 3.6f, TRUE }, // Whomp
};

struct Shadow gCurrShadow;
struct Shadow *s = &gCurrShadow;
#if !PERFORMANCE_CAPTURE && !COLLISION_PROFILING && !defined(VANILLA_DEBUG)
#define SHADOW_FLOOR_CACHE_SIZE 32
struct ShadowFloorCacheEntry {
    struct Object *owner;
    const BehaviorScript *behavior;
    struct GraphNode *model;
    struct GraphNodeRoot *root;
    struct Surface *floor;
    Vec3f position;
    f32 height;
    u32 generation, frame, queryContext;
    s32 level, area, action;
    u8 cellX, cellZ;
};
static struct ShadowFloorCacheEntry *sShadowFloorCache;
static s32 sShadowFloorCacheRequested;
static u32 sShadowFloorCacheMask;

void prepare_shadow_floor_cache(void) {
    if (sShadowFloorCacheRequested && sShadowFloorCache == NULL) {
        s32 entries = SHADOW_FLOOR_CACHE_SIZE;
        u32 bytes = entries * sizeof(*sShadowFloorCache);
        sShadowFloorCache = main_pool_alloc(bytes, MEMORY_POOL_LEFT);
        if (sShadowFloorCache != NULL) {
            bzero(sShadowFloorCache, bytes);
            sShadowFloorCacheMask = entries - 1;
        }
    }
}

void reset_shadow_floor_cache(void) {
    sShadowFloorCache = NULL;
    sShadowFloorCacheRequested = FALSE;
}
#endif

// Cache only the native floor query; water and shadow eligibility stay live.
static f32 shadow_find_static_floor(struct Object *obj, f32 x, f32 y, f32 z, struct Surface **floor,
                                    s8 shifted) {
#if PERFORMANCE_CAPTURE || COLLISION_PROFILING || defined(VANILLA_DEBUG)
    // Detailed diagnostics retain native query calls and candidate/timing counters.
    (void) obj;
    (void) shifted;
    return find_floor(x, y, z, floor);
#else
    if (gCurGraphNodeHeldObject != NULL || obj == gMarioObject || gCurGraphNodeObject == &gMirrorMario
        || shifted || obj->oFloor != NULL || gCollisionFlags != 0 || gCurGraphNodeRoot == NULL
#ifdef PUPPYPRINT_DEBUG
        || (fDebug && sPPDebugPage == PUPPYPRINT_PAGE_PROFILER)
#endif
        || (o != NULL && o == gMarioObject)) {
        // A floor query made by Mario also updates the platform floor cache.
        return find_floor(x, y, z, floor);
    }
    if (obj->behavior != segmented_to_virtual(bhvRedCoin)) {
        // Formation coins switch their lookup identity to bhvYellowCoin after spawn.
        if (!((obj->behavior == segmented_to_virtual(bhvYellowCoin) && obj->parentObj != NULL
               && obj->parentObj->behavior == segmented_to_virtual(bhvCoinFormation))
              || (obj->behavior == segmented_to_virtual(bhvExclamationBox)
                  && obj->oAction == EXCLAMATION_BOX_ACT_ACTIVE))) {
            return find_floor(x, y, z, floor);
        }
    }
    if (sShadowFloorCache == NULL) {
        // The render heap owns the free pool during traversal. Try before the next render.
        sShadowFloorCacheRequested = TRUE;
        return find_floor(x, y, z, floor);
    }
    uintptr_t address = (uintptr_t) obj;
    // Adjacent pool objects share low address bits on N64.
    u32 slot = ((address >> 4) ^ (address >> 9)) & sShadowFloorCacheMask;
    struct ShadowFloorCacheEntry *entry = &sShadowFloorCache[slot];
    // Native floor pass-through filters use global o, not the shadow owner.
    u32 queryContext = o != NULL && (o->activeFlags & ACTIVE_FLAG_MOVE_THROUGH_GRATE);
    s32 hit = entry->owner == obj && entry->behavior == obj->behavior && entry->action == obj->oAction
              && entry->model == obj->header.gfx.sharedChild && entry->root == gCurGraphNodeRoot
              && entry->level == gCurrLevelNum && entry->area == gCurrAreaIndex
              && entry->generation == gStaticSurfaceGeneration && entry->queryContext == queryContext
              && entry->position[0] == x && entry->position[1] == y && entry->position[2] == z
              && (entry->frame == gGlobalTimer || entry->frame + 1 == gGlobalTimer);
    if (!hit
        && !(x > -LEVEL_BOUNDARY_MAX && x < LEVEL_BOUNDARY_MAX && z > -LEVEL_BOUNDARY_MAX
             && z < LEVEL_BOUNDARY_MAX && y >= -1073741824.0f && y <= 1073741824.0f)) {
        return find_floor(x, y, z, floor);
    }
    s32 cellX = hit ? entry->cellX : GET_CELL_COORD(x);
    s32 cellZ = hit ? entry->cellZ : GET_CELL_COORD(z);
#if ROCKING_SHIP_LAZY_COLLISION
    if (gRockingShipPendingRows[cellZ] & (1u << cellX)) {
        return find_floor(x, y, z, floor);
    }
#endif
    if (gDynamicSurfacePartition[cellZ][cellX][SPATIAL_PARTITION_FLOORS] != NULL) {
        return find_floor(x, y, z, floor);
    }
    if (hit) {
        *floor = entry->floor;
        entry->frame = gGlobalTimer;
        // Preserve the ordinary logical floor-call count; no query nodes are fabricated.
        PUPPYPRINT_ADD_COUNTER(gPuppyCallCounter.collision_floor);
        return entry->height;
    }
    f32 height = find_floor(x, y, z, floor);
    if (*floor != NULL && (*floor)->object == NULL && !((*floor)->flags & SURFACE_FLAG_DYNAMIC)
        && gCollisionFlags == 0
        && gDynamicSurfacePartition[cellZ][cellX][SPATIAL_PARTITION_FLOORS] == NULL) {
        entry->owner = obj;
        entry->behavior = obj->behavior;
        entry->model = obj->header.gfx.sharedChild;
        entry->root = gCurGraphNodeRoot;
        entry->floor = *floor;
        vec3f_set(entry->position, x, y, z);
        entry->height = height;
        entry->generation = gStaticSurfaceGeneration;
        entry->frame = gGlobalTimer;
        entry->queryContext = queryContext;
        entry->level = gCurrLevelNum;
        entry->area = gCurrAreaIndex;
        entry->action = obj->oAction;
        entry->cellX = cellX;
        entry->cellZ = cellZ;
    } else {
        entry->owner = NULL;
    }
    return height;
#endif
}

#if JRB_PERF_TRIALS
#define JRB_SHADOW_REPLAY_CAPACITY 4096

enum JrbShadowReplayMode {
    JRB_SHADOW_RECORD = 1,
    JRB_SHADOW_REPLAY,
    JRB_SHADOW_VERIFY,
};

enum JrbShadowReplayQuery {
    JRB_SHADOW_FLOOR = 1,
    JRB_SHADOW_WATER,
};

struct JrbShadowReplayEntry {
    u32 frame;
    u32 kind;
    struct Object *owner;
    struct Object *actor;
    struct GraphNodeRoot *root;
    u32 generation;
    u32 flags;
    u32 filters;
    f32 x, y, z;
    s8 shifted;
    s16 area;
    s16 act;
    struct Surface *floor;
    f32 height;
};

// The benchmark loads the table only into a run of the exact recorded ELF.
volatile u32 gJrbShadowReplayMode;
u32 gJrbShadowReplayBaseFrame, gJrbShadowReplayCount, gJrbShadowReplayCursor;
u32 gJrbShadowReplayKeyMiss, gJrbShadowReplayOutputMiss, gJrbShadowReplayOverflow;
u32 gJrbShadowReplayFlagFallback;
u32 gJrbShadowReplayFloorRequests, gJrbShadowReplayWaterRequests;
u32 gJrbShadowReplayFloorNative, gJrbShadowReplayWaterNative;
u32 gJrbShadowReplayFloorAvoided, gJrbShadowReplayWaterAvoided;
struct JrbShadowReplayEntry gJrbShadowReplayEntries[JRB_SHADOW_REPLAY_CAPACITY];

static u32 jrb_shadow_float_bits(f32 value) {
    union {
        f32 value;
        u32 bits;
    } result = { .value = value };
    return result.bits;
}

static s32 jrb_shadow_replay_key_matches(const struct JrbShadowReplayEntry *record,
                                         const struct JrbShadowReplayEntry *query) {
    return record->frame == query->frame && record->kind == query->kind && record->owner == query->owner
           && record->actor == query->actor && record->root == query->root
           && record->generation == query->generation && record->flags == query->flags
           && record->filters == query->filters && record->shifted == query->shifted
           && record->act == query->act && record->area == query->area
           && jrb_shadow_float_bits(record->x) == jrb_shadow_float_bits(query->x)
           && jrb_shadow_float_bits(record->y) == jrb_shadow_float_bits(query->y)
           && jrb_shadow_float_bits(record->z) == jrb_shadow_float_bits(query->z);
}

static f32 jrb_shadow_query_floor(struct Object *obj, f32 x, f32 y, f32 z, struct Surface **floor,
                                  s8 shifted) {
    f32 height;
    if ((gJrbSubcellReceiverMode == 1 || gJrbSubcellReceiverMode == 2)
        && jrb_trial_subcell_receiver(x, y, z, floor, &height)) {
        return height;
    }
    return shadow_find_static_floor(obj, x, y, z, floor, shifted);
}

static f32 jrb_shadow_query(u32 kind, struct Object *obj, f32 x, f32 y, f32 z, struct Surface **floor,
                            s8 shifted) {
    u32 mode = gJrbShadowReplayMode;
    s32 isFloor = kind == JRB_SHADOW_FLOOR;
    if (mode < JRB_SHADOW_RECORD || mode > JRB_SHADOW_VERIFY) {
        if (isFloor) {
            return jrb_shadow_query_floor(obj, x, y, z, floor, shifted);
        }
        return find_water_level_and_floor(x, y, z, floor);
    }

    if (isFloor) {
        gJrbShadowReplayFloorRequests++;
    } else {
        gJrbShadowReplayWaterRequests++;
    }
    u32 filters = (o == gMarioObject) << 1;
    filters |= o != NULL
               && ((o->activeFlags & ACTIVE_FLAG_MOVE_THROUGH_GRATE)
                   || (o == gMarioObject && (gMarioState->flags & MARIO_VANISH_CAP)));
    struct JrbShadowReplayEntry query = {
        .frame = gGlobalTimer - gJrbShadowReplayBaseFrame,
        .kind = kind,
        .owner = obj,
        .actor = o,
        .root = gCurGraphNodeRoot,
        .generation = gStaticSurfaceGeneration,
        .flags = gCollisionFlags,
        .filters = filters,
        .x = x,
        .y = y,
        .z = z,
        .shifted = shifted,
        .area = gCurrAreaIndex,
        .act = gCurrActNum,
    };
    const struct JrbShadowReplayEntry *record = NULL;
    if (mode != JRB_SHADOW_RECORD && gJrbShadowReplayKeyMiss == 0) {
        u32 cursor = gJrbShadowReplayCursor;
        if (cursor >= gJrbShadowReplayCount || cursor >= JRB_SHADOW_REPLAY_CAPACITY
            || !jrb_shadow_replay_key_matches(&gJrbShadowReplayEntries[cursor], &query)) {
            // Once the route diverges all subsequent queries use the live collision data.
            gJrbShadowReplayKeyMiss++;
        } else {
            gJrbShadowReplayCursor++;
            record = &gJrbShadowReplayEntries[cursor];
        }
    }
    if (record != NULL && query.flags != 0) {
        // The native floor query consumes one-shot flags.
        gJrbShadowReplayFlagFallback++;
        record = NULL;
    }
    if (record != NULL && mode == JRB_SHADOW_REPLAY) {
        if (isFloor) {
            gJrbShadowReplayFloorAvoided++;
        } else {
            gJrbShadowReplayWaterAvoided++;
        }
        *floor = record->floor;
        return record->height;
    }

    f32 height;
    if (isFloor) {
        gJrbShadowReplayFloorNative++;
        height = shadow_find_static_floor(obj, x, y, z, floor, shifted);
    } else {
        gJrbShadowReplayWaterNative++;
        height = find_water_level_and_floor(x, y, z, floor);
    }
    if (record != NULL
        && (record->floor != *floor
            || jrb_shadow_float_bits(record->height) != jrb_shadow_float_bits(height))) {
        gJrbShadowReplayOutputMiss++;
    }
    if (mode == JRB_SHADOW_RECORD) {
        if (gJrbShadowReplayCount < JRB_SHADOW_REPLAY_CAPACITY) {
            query.floor = *floor;
            query.height = height;
            gJrbShadowReplayEntries[gJrbShadowReplayCount++] = query;
        } else {
            gJrbShadowReplayOverflow++;
        }
    }
    return height;
}

#if defined(VERTICAL_CULLING) && defined(SHADOW_VIEW_CULLING)
volatile u32 gJrbShadowEarlyTrial;
u32 gShadowEarlyFloorCullActivations;
u32 gShadowEarlyFloorCullRejections;
#endif
#endif

// Separate Mario's shadow from coplanar geometry without disabling depth tests.
#define MARIO_SHADOW_SURFACE_OFFSET 2.0f
#define MARIO_SHADOW_MAX_SURFACE_OFFSET 6.0f
#define MARIO_SHADOW_OFFSET_NEAR_DEPTH 1000.0f
#define MARIO_SHADOW_OFFSET_FAR_DEPTH 4000.0f
#define MARIO_WALL_SHADOW_BASE_RANGE 600.0f
#define MARIO_WALL_SHADOW_LOOKAHEAD_FRAMES 12.0f
// Heights are world units, measured before the final surface-normal offset.
#define MARIO_WALL_SHADOW_ORIGIN_HEIGHT 80.0f
#define SHADOW_RECEIVER_HEIGHT_TOLERANCE 80.0f
#define OBJECT_SHADOW_MAX_HEIGHT 1024.0f

/**
 * Shrink a shadow when its parent object is further from the floor, given the
 * initial size of the shadow and the current distance.
 */
f32 scale_shadow_with_distance(f32 initial, f32 distFromFloor) {
    if (distFromFloor <= 0.0f) {
        return initial;
    } else if (distFromFloor >= 600.0f) {
        return initial * 0.5f;
    } else {
        return initial * (1.0f - ((distFromFloor * 0.5f) / 600.0f));
    }
}

/**
 * Dim a shadow when its parent object is further from the ground.
 */
s32 dim_shadow_with_distance(u8 solidity, f32 distFromFloor) {
    if (solidity < 121) {
        return solidity;
    } else if (distFromFloor <= 0.0f) {
        return solidity;
    } else if (distFromFloor >= 600.0f) {
        return 120;
    } else {
        return (((120 - solidity) * distFromFloor) / 600.0f) + (f32) solidity;
    }
}

/**
 * Initialize a shadow. Return 0 on success, 1 on failure.
 *
 * @param pos Position of the parent object (not the shadow)
 * @param shadowScale Diameter of the shadow
 * @param overwriteSolidity Flag for whether the existing shadow solidity should
 *                          be dimmed based on its distance to the floor
 */
s32 init_shadow(f32 distToShadow, s16 shadowScale, s8 shadowType, u8 overwriteSolidity) {
    f32 baseScale;

    if (shadowType != SHADOW_SQUARE_PERMANENT) {
        // Set solidity and scale based on distance.

        if (overwriteSolidity) {
            s->solidity = dim_shadow_with_distance(overwriteSolidity, distToShadow);
        }

        baseScale = scale_shadow_with_distance(shadowScale, distToShadow);
    } else {
        s->solidity = overwriteSolidity;
        baseScale = shadowScale;
    }
    vec3f_set(s->scale, baseScale, baseScale, baseScale);

    return !(s->solidity);
}

/**
 * Linearly interpolate a shadow's solidity between zero and finalSolidity
 * depending on curr's relation to start and end.
 */
void linearly_interpolate_solidity_positive(u8 finalSolidity, s16 curr, s16 start, s16 end) {
    if (curr >= 0 && curr < start) {
        s->solidity = 0;
    } else if (end < curr) {
        s->solidity = finalSolidity;
    } else {
        s->solidity = (f32) finalSolidity * (curr - start) / (end - start);
    }
}

/**
 * Linearly interpolate a shadow's solidity between initialSolidity and zero
 * depending on curr's relation to start and end. Note that if curr < start,
 * the solidity will be zero.
 */
void linearly_interpolate_solidity_negative(u8 initialSolidity, s16 curr, s16 start, s16 end) {
    // The curr < start case is not handled. Thus, if start != 0, this function
    // will have the surprising behavior of hiding the shadow until start.
    // This is not necessarily a bug, since this function is only used once,
    // with start == 0.
    if (curr >= start && end >= curr) {
        s->solidity = ((f32) initialSolidity * (1.0f - (f32) (curr - start) / (end - start)));
    } else {
        s->solidity = 0;
    }
}

/**
 * Change a shadow's solidity based on the player's current animation frame.
 */
s32 correct_shadow_solidity_for_animations(u8 initialSolidity) {
    s16 animFrame = gMarioObject->header.gfx.animInfo.animFrame;
    switch (gMarioObject->header.gfx.animInfo.animID) {
        case MARIO_ANIM_IDLE_ON_LEDGE:
            return SHADOW_SOLIDITY_NO_SHADOW;
        case MARIO_ANIM_FAST_LEDGE_GRAB:
            linearly_interpolate_solidity_positive(initialSolidity, animFrame, 5, 14);
            return SHADOW_SOILDITY_ALREADY_SET;
        case MARIO_ANIM_SLOW_LEDGE_GRAB:
            linearly_interpolate_solidity_positive(initialSolidity, animFrame, 21, 33);
            return SHADOW_SOILDITY_ALREADY_SET;
        case MARIO_ANIM_CLIMB_DOWN_LEDGE:
            linearly_interpolate_solidity_negative(initialSolidity, animFrame, 0, 5);
            return SHADOW_SOILDITY_ALREADY_SET;
        default:
            return SHADOW_SOLIDITY_NOT_YET_SET;
    }
}

#ifdef ENABLE_VANILLA_LEVEL_SPECIFIC_CHECKS
/**
 * Slightly change the height of a shadow in levels with lava.
 */
void correct_lava_shadow_height(f32 *floorHeight) {
    if (gCurrLevelNum == LEVEL_BITFS) {
        if (*floorHeight < -3000.0f) {
            *floorHeight = -3062.0f;
            s->isDecal = FALSE;
        } else if (*floorHeight > 3400.0f) {
            *floorHeight = 3492.0f;
            s->isDecal = FALSE;
        }
    } else if (gCurrLevelNum == LEVEL_LLL && gCurrAreaIndex == 1) {
        *floorHeight = 5.0f;
        s->isDecal = FALSE;
    }
}
#endif

/**
 * Add a shadow to the given display list.
 * shadowType 0 uses a circle texture, the rest use a square texture.
 * Uses environment alpha for shadow solidity.
 * The caller reserves four commands, or five when tint is nonnegative.
 */
static void add_shadow_to_display_list(Gfx *displayListHead, s8 shadowType, s32 smallTexture,
                                       s32 tint) {
    const Gfx *material = shadowType == SHADOW_CIRCLE ? dl_shadow_circle : dl_shadow_square;
#if defined(HD_SHADOWS) && defined(SHADOW_TEXTURE_LOD) && !defined(SHADOW_TEXTURE_REUSE)
    if (smallTexture) {
        material = shadowType == SHADOW_CIRCLE ? dl_shadow_circle_32 : dl_shadow_square_32;
    }
#else
    (void) smallTexture;
#endif
#ifdef HD_SHADOWS
    if (s->usesClassicCircle) {
        material = dl_shadow_circle_classic;
    }
#endif
    gSPDisplayList(displayListHead++, material);
    if (tint >= 0) {
        gDPSetCombineLERP(displayListHead++, 0, 0, 0, ENVIRONMENT, TEXEL0, 0, ENVIRONMENT, 0, 0, 0, 0,
                          ENVIRONMENT, TEXEL0, 0, ENVIRONMENT, 0);
    }
    s32 color = tint >= 0 ? tint : 255;
    gDPSetEnvColor(displayListHead++, color, color, color, s->solidity);
    gSPDisplayList(displayListHead++, dl_shadow_end);
    gSPEndDisplayList(displayListHead);
}

// Priority shadows sit above their receivers, so decal depth proximity is not reliable.
static void add_priority_shadow_to_display_list(Gfx *displayList, s8 shadowType) {
    // Decal mode can reject raised quads at close or steep viewing angles.
    // Keep depth comparison and the texture's soft edge, then restore the layer.
    s32 zBuffer = gCurGraphNodeMasterList != NULL
                  && (gCurGraphNodeMasterList->node.flags & GRAPH_RENDER_Z_BUFFER);
    gSPDisplayList(displayList, shadowType == SHADOW_CIRCLE ? dl_shadow_circle : dl_shadow_square);
    gDPSetEnvColor(displayList + 1, 255, 255, 255, s->solidity);
    gDPPipeSync(displayList + 2);
    gDPSetRenderMode(displayList + 3, (zBuffer ? G_RM_AA_ZB_XLU_SURF : G_RM_AA_XLU_SURF) & ~AA_EN,
                     (zBuffer ? G_RM_AA_ZB_XLU_SURF2 : G_RM_AA_XLU_SURF2) & ~AA_EN);
    gSPDisplayList(displayList + 4, dl_shadow_end);
    gDPPipeSync(displayList + 5);
    gDPSetRenderMode(displayList + 6, zBuffer ? G_RM_AA_ZB_XLU_DECAL : G_RM_AA_XLU_SURF,
                     zBuffer ? G_RM_AA_ZB_XLU_DECAL2 : G_RM_AA_XLU_SURF2);
    gSPEndDisplayList(displayList + 7);
}

/** Project Mario's front cue onto the nearest solid surface ahead. */
Gfx *create_mario_wall_shadow(Vec3f pos, s16 shadowScale, u8 shadowSolidity) {
    struct MarioState *m = gMarioState;
    if (m == NULL || gMarioObject == NULL || gCurGraphNodeHeldObject != NULL
        || gCurGraphNodeObject != (struct GraphNodeObject *) gMarioObject
        || (m->action & ACT_FLAG_INTANGIBLE) || shadowSolidity == 0) {
        return NULL;
    }
    u8 mode = game_options_get(GO_FRONT_SHADOW);
    if (mode == FRONT_SHADOW_OFF
        || (mode == FRONT_SHADOW_SWIM_FLY && !(m->action & ACT_FLAG_SWIMMING)
            && m->action != ACT_FLYING)) {
        return NULL;
    }

    Vec3f origin, ray, hit;
    vec3f_copy(origin, m->pos);
    origin[1] += MARIO_WALL_SHADOW_ORIGIN_HEIGHT;
    f32 range = MARIO_WALL_SHADOW_BASE_RANGE + absf(m->forwardVel) * MARIO_WALL_SHADOW_LOOKAHEAD_FRAMES;
    f32 horizontalRange = range * coss(m->faceAngle[0]);
    vec3f_set(ray, horizontalRange * sins(m->faceAngle[1]), range * sins(m->faceAngle[0]),
              horizontalRange * coss(m->faceAngle[1]));
    // Sloped terrain can belong to any solid-surface partition.
    s32 flags = RAYCAST_FIND_FLOOR | RAYCAST_FIND_WALL | RAYCAST_FIND_CEIL | RAYCAST_MARIO_WALL
                | RAYCAST_IGNORE_INTANGIBLE;
    if (m->flags & MARIO_VANISH_CAP) {
        flags |= RAYCAST_IGNORE_VANISH_CAP_WALL;
    }
    struct Surface *wall = NULL;
    f32 distance = find_surface_on_ray(origin, ray, &wall, hit, flags);
    if (wall == NULL || wall->type == SURFACE_DEATH_PLANE || distance >= range
        || wall->normal.x * ray[0] + wall->normal.y * ray[1] + wall->normal.z * ray[2] >= -1.0f) {
        return NULL;
    }

    u8 solidity = shadowSolidity * (1.0f - distance / range);
    if (solidity == 0) {
        return NULL;
    }
    Gfx *displayList = alloc_display_list(8 * sizeof(Gfx));
    if (displayList == NULL) {
        return NULL;
    }
    s->solidity = solidity;
    vec3f_set(s->floorNormal, wall->normal.x, wall->normal.y, wall->normal.z);
    f32 scale = shadowScale * (0.6f + 0.4f * distance / range);
    vec3f_set(s->scale, scale, scale, scale);
    for (s32 axis = 0; axis < 3; axis++) {
        pos[axis] = hit[axis] + s->floorNormal[axis] * MARIO_SHADOW_SURFACE_OFFSET;
    }
    s->isDecal = TRUE;
    s->hasPriority = TRUE;
    add_priority_shadow_to_display_list(displayList, SHADOW_CIRCLE);
    return displayList;
}

#if !COLLISION_PROFILING && !defined(VANILLA_DEBUG)
static ALWAYS_INLINE s32 shadow_can_skip_water(s32 x, f32 y, s32 z, f32 floorHeight) {
    // A single region's height is live. Multiple regions need the normal cell map
    // and region ordering. A water triangle can be a receiver in either case.
    if (gEnvironmentRegions != NULL
        && (gEnvironmentRegions[0] != 1
            || (floorHeight <= gEnvironmentRegions[6] && y >= gEnvironmentRegions[6]
                && x > gEnvironmentRegions[2] && x < gEnvironmentRegions[4]
                && z > gEnvironmentRegions[3] && z < gEnvironmentRegions[5]))) {
        return FALSE;
    }
    return !is_outside_level_bounds(x, z)
           && surface_query_cell_is_empty(GET_CELL_COORD(x), GET_CELL_COORD(z), SPATIAL_PARTITION_WATER,
                                          SURFACE_QUERY_STATIC);
}
#endif

//! HACKERSM64_DO:
//      - Breakout create_shadow_below_xyz into multiple functions
/**
 * Create a shadow at the absolute position given, with the given parameters.
 * Return a pointer to the display list representing the shadow.
 */
static Gfx *create_floor_shadow(Vec3f pos, s16 shadowScale, u8 shadowSolidity, s8 shadowType,
                                s8 shifted, Gfx *scratch) {
    struct Object *obj = gCurGraphNodeObjectNode;
    // Check if the object exists.
    if (obj == NULL) {
        return NULL;
    }

    // The floor underneath the object.
    struct Surface *floor = NULL;
    // The y-position of the floor (or water or lava) underneath the object.
    f32 floorHeight = FLOOR_LOWER_LIMIT_MISC;
    f32 x = pos[0];
    f32 y = pos[1];
    f32 z = pos[2];
    s8 isPlayer = (obj == gMarioObject);
    s8 notHeldObj = (gCurGraphNodeHeldObject == NULL);

#if JRB_PERF_TRIALS && defined(VERTICAL_CULLING) && defined(SHADOW_VIEW_CULLING)
    // Bound the range of possible receivers before running the floor and water queries.
    if (gJrbShadowEarlyTrial && gCurrLevelNum == LEVEL_JRB && gCollisionFlags == 0 && notHeldObj
        && !isPlayer && gCurGraphNodeObject != &gMirrorMario
        && (shadowType == SHADOW_CIRCLE || shadowType == SHADOW_SQUARE
            || shadowType == SHADOW_SQUARE_PERMANENT)) {
        f32 receiverMinY = MAX(FLOOR_LOWER_LIMIT_MISC, y - OBJECT_SHADOW_MAX_HEIGHT);
        f32 receiverMaxY = y + SHADOW_RECEIVER_HEIGHT_TOLERANCE;
        // Include the largest possible Snufit scale increase.
        f32 radius = absf((f32) shadowScale) * 1.8f + 2.0f;
        gShadowEarlyFloorCullActivations++;
        if (geo_shadow_outside_vertical_view_y_range(pos, receiverMinY, receiverMaxY, radius)) {
            gShadowEarlyFloorCullRejections++;
            return NULL;
        }
    }
#endif

    // Attempt to use existing floors before finding a new one.
    if (notHeldObj && isPlayer && gMarioState->floor) {
        // The object is Mario and has a referenced floor.
        floor = gMarioState->floor;
        floorHeight = gMarioState->floorHeight;
    } else if (notHeldObj && (gCurGraphNodeObject != &gMirrorMario) && obj->oFloor) {
        // The object is not Mario but has a referenced floor.
        //! Some objects only get their oFloor from bhv_init_room, which skips dynamic floors.
        floor = obj->oFloor;
        floorHeight = obj->oFloorHeight;
    } else {
        // The object has no referenced floor, so find a new one.
        // gCollisionFlags |= COLLISION_FLAG_RETURN_FIRST;
#if JRB_PERF_TRIALS
        if (gCurrLevelNum == LEVEL_JRB && (gJrbShadowReplayMode || gJrbSubcellReceiverMode)) {
            floorHeight = jrb_shadow_query(JRB_SHADOW_FLOOR, obj, x, y, z, &floor, shifted);
        } else
#endif
        {
            floorHeight = shadow_find_static_floor(obj, x, y, z, &floor, shifted);
        }

        // No shadow if the position is OOB.
        if (floor == NULL) {
            return NULL;
        }

        // Skip shifting the shadow height later, since the find_floor call above uses the already
        // shifted position.
        shifted = FALSE;
    }

    // The shadow is a decal by default.
    s->isDecal = TRUE;

    // Check for water under the shadow.
    struct Surface *waterFloor = NULL;
    f32 waterLevel;
#if JRB_PERF_TRIALS
    if (gCurrLevelNum == LEVEL_JRB && gJrbShadowReplayMode) {
        waterLevel = jrb_shadow_query(JRB_SHADOW_WATER, obj, x, y, z, &waterFloor, FALSE);
    } else
#endif
    {
#if !COLLISION_PROFILING && !defined(VANILLA_DEBUG)
        if (shadow_can_skip_water(x, y, z, floorHeight)) {
            waterLevel = FLOOR_LOWER_LIMIT_MISC;
        } else
#endif
        {
            waterLevel = find_water_level_and_floor(x, y, z, &waterFloor);
        }
    }

    // Whether the floor is an environment box rather than an actual surface.
    s32 isEnvBox = FALSE;
    s32 onCarpet = FALSE;

    if (waterLevel > FLOOR_LOWER_LIMIT_MISC && y >= waterLevel && floorHeight <= waterLevel) {
        // Skip shifting the shadow height later, since the find_water_level_and_floor call above uses
        // the already shifted position.
        shifted = FALSE;

        // If there is water under the shadow, put the shadow on the water.
        floorHeight = waterLevel;

        // Don't use the decal layer, since water is transparent.
        s->isDecal = FALSE;

        // Check whether the water is an environment box or a water surface.
        if (waterFloor != NULL) { // Water surfaces:
            floor = waterFloor;
        } else { // Environment boxes:
            isEnvBox = TRUE;
        }
    } else { // Normal surfaces:
        TerrainData type = floor->type;
        if (type == SURFACE_DEATH_PLANE && notHeldObj
            && (isPlayer || gCurGraphNodeObject == &gMirrorMario)) {
            return NULL;
        }
        if (type == SURFACE_ICE) {
            // Stock ice is usually transparent. The lab's ice lanes, rims and
            // sculptures are opaque, so their shadows need the decal layer.
            s->isDecal = (gCurrLevelNum == LEVEL_PHYSICS_LAB);
#ifdef ENABLE_VANILLA_LEVEL_SPECIFIC_CHECKS
        } else if (type == SURFACE_BURNING) {
            // Set the shadow height to the lava height in specific areas.
            correct_lava_shadow_height(&floorHeight);
#endif
        } else if (floor->object != NULL
                   && floor->object->behavior == segmented_to_virtual(bhvPlatformOnTrack)
                   && floor->object->oPlatformOnTrackType == PLATFORM_ON_TRACK_TYPE_CARPET) {
            // The opaque carpet ripples below its collision plane. Project a
            // regular depth-tested shadow above the ripples, even when shifted.
            onCarpet = TRUE;
            s->isDecal = FALSE;
        }
    }

    f32 nx, ny, nz;
    if (isEnvBox) {
        // Assume the floor is flat.
        nx = 0.0f;
        ny = 1.0f;
        nz = 0.0f;
    } else {
        // Read the floor's normals.
        nx = floor->normal.x;
        ny = floor->normal.y;
        nz = floor->normal.z;

        // No shadow if the y-normal is negative (an unexpected result).
        if (ny <= 0.0f) {
            return NULL;
        }

        // If the animation changes the shadow position, move its height to the new position.
        if (shifted) {
            floorHeight = -((x * nx) + (z * nz) + floor->originOffset) / ny;
        }
    }

    // No shadow if the floor is lower than expected possible,
    if (floorHeight < FLOOR_LOWER_LIMIT_MISC) {
        return NULL;
    }

    // Get the vertical distance to the shadow, now that the final shadow height is set.
    f32 distToShadow = (y - floorHeight);

    // Allow a small height mismatch when the receiver is above the object.
    if (distToShadow < -SHADOW_RECEIVER_HEIGHT_TOLERANCE) {
        return NULL;
    }

    // No shadow if the non-Mario object is too high.
    if (!isPlayer && distToShadow > OBJECT_SHADOW_MAX_HEIGHT) {
        return NULL;
    }

    vec3f_set(s->floorNormal, nx, ny, nz);

    if (isPlayer) {
        // Set the shadow solidity manually for certain Mario animations.
        s32 solidityAction = correct_shadow_solidity_for_animations(shadowSolidity);
        switch (solidityAction) {
            case SHADOW_SOLIDITY_NO_SHADOW:
                return NULL;
            case SHADOW_SOILDITY_ALREADY_SET:
                if (init_shadow(distToShadow, shadowScale, shadowType, /* overwriteSolidity */ 0)) {
                    return NULL;
                }
                break;
            case SHADOW_SOLIDITY_NOT_YET_SET:
                if (init_shadow(distToShadow, shadowScale, shadowType, shadowSolidity)) {
                    return NULL;
                }
                break;
            default:
                return NULL;
        }
    } else {
        if (init_shadow(distToShadow, shadowScale, shadowType, shadowSolidity)) {
            return NULL;
        }

        if (distToShadow > 0.0f && gCurGraphNodeObject != &gMirrorMario
            && obj->behavior == segmented_to_virtual(bhvSnufit)) {
            // Offset some of the normal shrink and fade as the Snufit rises.
            f32 heightFraction = MIN(distToShadow / 600.0f, 1.0f);
            f32 scale = s->scale[0] + shadowScale * 0.2f * heightFraction;
            vec3f_set(s->scale, scale, scale, scale);
            s->solidity = MIN(s->solidity + 40.0f * heightFraction, 255.0f);
        }

        // Get the scaling modifiers for rectangular shadows (Whomp and Spindel).
        if (shadowType >= SHADOW_RECTANGLE_HARDCODED_OFFSET) {
            s8 idx = shadowType - SHADOW_RECTANGLE_HARDCODED_OFFSET;
            s->scale[0] *= sShadowRectangles[idx].scaleX;
            s->scale[2] *= sShadowRectangles[idx].scaleZ;
            if (sShadowRectangles[idx].scaleWithDistance) {
                scale_shadow_with_distance(s->scale[0], distToShadow);
                scale_shadow_with_distance(s->scale[2], distToShadow);
            }
        }
    }

#if defined(VERTICAL_CULLING) && defined(SHADOW_VIEW_CULLING)
    if (notHeldObj && !isPlayer && gCurGraphNodeObject != &gMirrorMario
        && (shadowType == SHADOW_CIRCLE || shadowType == SHADOW_SQUARE
            || shadowType == SHADOW_SQUARE_PERMANENT)) {
        Vec3f shadowPosition = { x, floorHeight, z };
        // The regular quad has (+/-1, 0, +/-1) corners. Its normalized plane
        // rotation fits within 1.5 times the final uniform scale; pad rounding.
        f32 radius = absf(s->scale[0]) * 1.5f + 2.0f;
        if (geo_shadow_outside_vertical_view(shadowPosition, radius)) {
            return NULL;
        }
    }
#endif

    s32 tint = -1;
    if (notHeldObj && gCurGraphNodeObject != &gMirrorMario
        && obj->behavior == segmented_to_virtual(bhvBowser) && obj->oAction == BOWSER_ACT_TELEPORT) {
        tint = 255 - obj->oOpacity;
    }
    // The animated carpet uses its own translucent layer and classic circle.
    s->hasPriority = !onCarpet && notHeldObj && (isPlayer || gCurGraphNodeObject == &gMirrorMario);
    Gfx *displayList = s->hasPriority ? NULL : scratch;
#ifdef TARGET_N64
    s->usesMovingReceiver =
        !isEnvBox && (floor->object != NULL || (floor->flags & SURFACE_FLAG_DYNAMIC));
    if (s->usesMovingReceiver) {
        displayList = NULL;
    }
#endif
    if (displayList == NULL) {
        s32 commands = tint >= 0 ? 5 : 4;
        if (s->hasPriority) {
            commands = 8;
        }
        displayList = alloc_display_list(commands * sizeof(Gfx));
        if (displayList == NULL) {
            return NULL;
        }
    }

    // Keep the shadow's native material and depth mode during the object's fade.
    if (notHeldObj && gCurGraphNodeObject != &gMirrorMario && geo_is_hidden_blue_coin_preview(obj)) {
        s->solidity = (s->solidity + 1) / 2;
    } else {
        u8 alpha = geo_object_fade_alpha();
        if (alpha != 0) {
            s->solidity = (s->solidity * alpha + 127) / 255;
        }
    }

    // Generate the shadow display list with type and solidity.
    s32 smallTexture = FALSE;
#if defined(HD_SHADOWS) && defined(SHADOW_TEXTURE_LOD) && !defined(SHADOW_TEXTURE_REUSE)
    if (notHeldObj && !isPlayer && gCurGraphNodeObject != &gMirrorMario
        && (shadowType == SHADOW_CIRCLE || shadowType == SHADOW_SQUARE
            || shadowType == SHADOW_SQUARE_PERMANENT)) {
        Vec3f shadowPosition = { x, floorHeight, z };
        smallTexture = geo_shadow_uses_small_texture(shadowPosition, absf(s->scale[0]) * 1.5f + 2.0f);
    }
#endif
    s->usesClassicCircle = onCarpet && isPlayer && notHeldObj && shadowType == SHADOW_CIRCLE;
    if (s->hasPriority) {
        add_priority_shadow_to_display_list(displayList, shadowType);
    } else {
        add_shadow_to_display_list(displayList, shadowType, smallTexture, tint);
    }

    // Move the shadow position to the floor height.
    pos[1] = floorHeight + (onCarpet ? 5.0f : 0.0f);

    if (s->hasPriority) {
        f32 surfaceOffset = MARIO_SHADOW_SURFACE_OFFSET;
        if (gCurGraphNodeCamera != NULL) {
            Vec3f cameraPosition;
            linear_mtxf_mul_vec3f_and_translate(gCameraTransform, cameraPosition, pos);
            f32 distanceFraction = (-cameraPosition[2] - MARIO_SHADOW_OFFSET_NEAR_DEPTH)
                                   / (MARIO_SHADOW_OFFSET_FAR_DEPTH - MARIO_SHADOW_OFFSET_NEAR_DEPTH);
            distanceFraction = MAX(0.0f, MIN(1.0f, distanceFraction));
            surfaceOffset +=
                distanceFraction * (MARIO_SHADOW_MAX_SURFACE_OFFSET - MARIO_SHADOW_SURFACE_OFFSET);
        }
        // Use the floor normal so steep slopes get the same separation as flat
        // floors. Apply this after sizing/fading to preserve the actual height.
        pos[0] += nx * surfaceOffset;
        pos[1] += ny * surfaceOffset;
        pos[2] += nz * surfaceOffset;
    }

    return displayList;
}

Gfx *create_shadow_below_xyz(Vec3f pos, s16 shadowScale, u8 shadowSolidity, s8 shadowType, s8 shifted) {
    return create_floor_shadow(pos, shadowScale, shadowSolidity, shadowType, shifted, NULL);
}

#ifdef TARGET_N64
Gfx *create_jrb_shadow_below_xyz(Vec3f pos, s16 shadowScale, u8 shadowSolidity, s8 shadowType,
                                 s8 shifted, Gfx scratch[5]) {
    return create_floor_shadow(pos, shadowScale, shadowSolidity, shadowType, shifted, scratch);
}
#endif
