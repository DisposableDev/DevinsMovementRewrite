#ifndef SHADOW_H
#define SHADOW_H

#include <PR/ultratypes.h>
#include <PR/gbi.h>

#include "config.h"
#include "types.h"

#if !PERFORMANCE_CAPTURE && !COLLISION_PROFILING && !defined(VANILLA_DEBUG)
// Allocate ahead of the temporary scene-graph heap. Forget before rewinding the area pool.
void prepare_shadow_floor_cache(void);
void reset_shadow_floor_cache(void);
#else
#define prepare_shadow_floor_cache() ((void) 0)
#define reset_shadow_floor_cache() ((void) 0)
#endif

/**
 * Shadow types. Shadows are circles, squares, or hardcoded rectangles, and
 * can be composed of either 4 or 9 vertices.
 */
enum ShadowType {
#ifdef LEGACY_SHADOW_IDS
    LEGACY_SHADOW_CIRCLE_9_VERTS = 0,
    LEGACY_SHADOW_CIRCLE_4_VERTS = 1,
    LEGACY_SHADOW_CIRCLE_4_VERTS_FLAT_UNUSED = 2,
    LEGACY_SHADOW_SQUARE_PERMANENT = 10,
    LEGACY_SHADOW_SQUARE_SCALABLE = 11,
    LEGACY_SHADOW_SQUARE_TOGGLABLE = 12,
    LEGACY_SHADOW_CIRCLE_PLAYER = 99,

    SHADOW_CIRCLE = 5,
    SHADOW_CIRCLE_PLAYER = SHADOW_CIRCLE,
    SHADOW_CIRCLE_4_VERTS = SHADOW_CIRCLE,
    SHADOW_CIRCLE_9_VERTS = SHADOW_CIRCLE,
    SHADOW_SQUARE = 6,
    SHADOW_SQUARE_PERMANENT = 7,
    SHADOW_SQUARE_SCALABLE = SHADOW_SQUARE,
    SHADOW_SQUARE_TOGGLABLE = SHADOW_SQUARE,
#else
    SHADOW_CIRCLE = 0,
    SHADOW_CIRCLE_PLAYER = SHADOW_CIRCLE,
    SHADOW_CIRCLE_4_VERTS = SHADOW_CIRCLE,
    SHADOW_CIRCLE_9_VERTS = SHADOW_CIRCLE,
    SHADOW_SQUARE = 1,
    SHADOW_SQUARE_PERMANENT = 2,
    SHADOW_SQUARE_SCALABLE = SHADOW_SQUARE,
    SHADOW_SQUARE_TOGGLABLE = SHADOW_SQUARE,
#endif
    /**
     * This defines an offset after which rectangular shadows with custom
     * widths and heights can be defined.
     */
    SHADOW_RECTANGLE_HARDCODED_OFFSET = 50,
    SHADOW_RECTANGLE_SPINDEL = (0 + SHADOW_RECTANGLE_HARDCODED_OFFSET),
    SHADOW_RECTANGLE_WHOMP = (1 + SHADOW_RECTANGLE_HARDCODED_OFFSET),
};

/**
 * Encapsulation of information about a shadow.
 */
struct Shadow {
    /* Normal vector of the floor. */
    Vec3f floorNormal;
    /* Size of the shadow. */
    Vec3f scale;
    /* Initial solidity of the shadow, from 0 to 255 (just an alpha value). */
    Alpha solidity;
    /*
     * Whether the shadow is a decal or not.
     * It should not be a decal when it's on a transparent surface (water, lava, ice, flying carpet,
     * etc.).
     */
    s8 isDecal;
    /* Mario/mirror floor shadows and Mario's front cue use the final depth-tested layer. */
    s8 hasPriority;
    s8 usesClassicCircle;
#ifdef TARGET_N64
    s8 usesMovingReceiver;
#endif
};

enum ShadowSolidity {
    /**
     * Constant to indicate that a shadow should not be drawn.
     * This is used to disable shadows during specific frames of Mario's
     * animations.
     */
    SHADOW_SOLIDITY_NO_SHADOW,
    /**
     * Constant to indicate that a shadow's solidity has been pre-set by a previous
     * function and should not be overwritten.
     */
    SHADOW_SOILDITY_ALREADY_SET,
    /**
     * Constant to indicate that a shadow's solidity has not yet been set.
     */
    SHADOW_SOLIDITY_NOT_YET_SET,
};

/**
 * A struct containing info about hardcoded rectangle shadows.
 */
typedef struct {
    /* X scale of the rectangle. */
    f32 scaleX;
    /* Z scale of the rectangle. */
    f32 scaleZ;
    /* Flag for if this shadow be smaller when its object is further away. */
    u8 scaleWithDistance : 1;
} ShadowRectangle;

extern struct Shadow gCurrShadow;

/**
 * Given the (x, y, z) location of an object, create a shadow below that object
 * with the given initial solidity and "shadowType" (described above).
 */
Gfx *create_shadow_below_xyz(Vec3f pos, s16 shadowScale, u8 shadowSolidity, s8 shadowType, s8 shifted);
#ifdef TARGET_N64
Gfx *create_jrb_shadow_below_xyz(Vec3f pos, s16 shadowScale, u8 shadowSolidity, s8 shadowType,
                                 s8 shifted, Gfx scratch[5]);
#endif
// On success, writes the world-space receiver position to pos and updates gCurrShadow.
// Returns NULL without changing pos when no front shadow can be drawn.
Gfx *create_mario_wall_shadow(Vec3f pos, s16 shadowScale, u8 shadowSolidity);

#endif // SHADOW_H
