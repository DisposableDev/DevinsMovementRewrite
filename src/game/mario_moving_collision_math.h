#ifndef MARIO_MOVING_COLLISION_MATH_H
#define MARIO_MOVING_COLLISION_MATH_H

#include "types.h"

// Inputs are borrowed; this API retains no pointers. Outputs must be non-null,
// writable and separate from each other and from input storage.
// Convex hull of (0, 0, 0), (0, height, 0) and two horizontal disks.
// Dimensions are finite world units; height/radii are nonnegative and disk heights are body-relative.
struct MovingBodyProfile {
    f32 height;
    f32 diskHeight[2];
    f32 diskRadius[2];
};

// Positions and profile dimensions use world units; plane normals are unit length.
// Full-profile origins satisfy dot(normal, position) >= offset.
// Nonnegative support relaxes offset at zero body fraction.
// source and pressing are caller metadata, ignored by this API.
struct MovingContactPlane {
    Vec3f normal;
    f32 offset;
    f32 support;
    struct Object *source;
    u8 pressing;
};

enum MovingCastResult {
    // An unresolved cast requires conservative handling; it does not prove clearance.
    MOVING_CAST_INDETERMINATE = -1,
    MOVING_CAST_CLEAR,
    MOVING_CAST_HIT
};

// Write the farthest body-relative point and return its dot product with direction.
// Any finite direction is allowed; the return value is a distance only for a unit direction.
f32 moving_body_support(struct MovingBodyProfile *profile, Vec3f direction, Vec3f point);

// Return a conservative separation bound in world units, or MOVING_CAST_INDETERMINATE.
// Zero includes overlap and numerically near contact; it does not prove exact contact.
// The unit normal points from triangle toward body and is valid only for positive separation.
f32 moving_triangle_distance(struct MovingBodyProfile *profile, Vec3f position, Vec3f vertices[3],
                             Vec3f normal);

// Linearly sweep body origin and corresponding triangle vertices; winding defines the front side.
// before and after may share storage for a fixed triangle.
// Only MOVING_CAST_HIT supplies a fraction in [0, 1] and an outward unit normal.
// Contact includes the numerical skin and may occur at fraction zero.
s32 moving_triangle_cast(struct MovingBodyProfile *profile, Vec3f start, Vec3f end, Vec3f before[3],
                         Vec3f after[3], f32 *fraction, Vec3f normal);

// Numerically project to the nearest feasible origin; count >= 0 and bodyFraction is in [0, 1].
// Constraints use dot(normal, origin) >= offset - (1 - bodyFraction) * support, with tolerance.
// TRUE writes result; FALSE leaves it unspecified and does not prove mathematical infeasibility.
s32 moving_project_position(Vec3f desired, struct MovingContactPlane *planes, s32 count,
                            f32 bodyFraction, Vec3f result);

// Approximate feasible uniform profile fraction times 160; 161 means the full profile fits.
// Feasibility permits projection away from desired. Zero means no positive fit was resolved.
f32 moving_contact_clearance(Vec3f desired, struct MovingContactPlane *planes, s32 count);

#endif
