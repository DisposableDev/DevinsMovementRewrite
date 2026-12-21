#include <PR/ultratypes.h>

#include "debug_utils.h"
#include "gd_math.h"
#include "gd_types.h"
#include "joints.h"
#include "macros.h"
#include "objects.h"
#include "skin.h"
#include "skin_movement.h"

/* bss */
struct ObjWeight *sResetCurWeight;
static Mat4f D_801B9EA8;            // HACKERSM64_DO: rename to sHead2Mtx?
static struct ObjJoint *D_801B9EE8; // set but not used

/* @ 22FDB0 for 0x180 */
void func_801815E0(Mat4f *mtx) {
    struct GdVec3f scratchVec;

    scratchVec.x = (*mtx)[0][0];
    scratchVec.y = (*mtx)[0][1];
    scratchVec.z = (*mtx)[0][2];
    gd_normalize_vec3f(&scratchVec);
    (*mtx)[0][0] = scratchVec.x;
    (*mtx)[0][1] = scratchVec.y;
    (*mtx)[0][2] = scratchVec.z;

    scratchVec.x = (*mtx)[1][0];
    scratchVec.y = (*mtx)[1][1];
    scratchVec.z = (*mtx)[1][2];
    gd_normalize_vec3f(&scratchVec);
    (*mtx)[1][0] = scratchVec.x;
    (*mtx)[1][1] = scratchVec.y;
    (*mtx)[1][2] = scratchVec.z;

    scratchVec.x = (*mtx)[2][0];
    scratchVec.y = (*mtx)[2][1];
    scratchVec.z = (*mtx)[2][2];
    gd_normalize_vec3f(&scratchVec);
    (*mtx)[2][0] = scratchVec.x;
    (*mtx)[2][1] = scratchVec.y;
    (*mtx)[2][2] = scratchVec.z;
}

/* @ 22FF30 for 0xDC */
/* called with ObjNext->unk1A8 (variable obj ptr?) ->unk20 or ->unk24 ptr*/
// HACKERSM64_DO: figure out the proper object type for a0
void scale_verts(struct ObjGroup *a0) {
    register f32 sp1C;
    register struct ListNode *link;
    struct ObjVertex *vtx;

    for (link = a0->firstMember; link != NULL; link = link->next) {
        vtx = (struct ObjVertex *) link->obj;

        if ((sp1C = vtx->scaleFactor) != 0.0f) {
            vtx->pos.x = vtx->initPos.x * sp1C;
            vtx->pos.y = vtx->initPos.y * sp1C;
            vtx->pos.z = vtx->initPos.z * sp1C;
        } else {
            vtx->pos.x = vtx->pos.y = vtx->pos.z = 0.0f;
        }
    }
}

/* @ 23000C for 0x58; orig name: func8018183C*/
void move_skin(struct ObjNet *net) {
    UNUSED u8 filler[8];

    if (net->shapePtr != NULL) {
        scale_verts(net->shapePtr->scaledVtxGroup);
    }
}

/* @ 230064 for 0x13C*/
void func_80181894(struct ObjJoint *joint) {
    const struct ObjGroup *weights = joint->weightGrp;
    if (weights == NULL) {
        return;
    }

    // Every weight uses the same joint matrix. Keep its coefficients local and
    // preserve the transform and accumulation order used by the shared helper.
    const f32 m00 = joint->matE8[0][0], m01 = joint->matE8[0][1], m02 = joint->matE8[0][2];
    const f32 m10 = joint->matE8[1][0], m11 = joint->matE8[1][1], m12 = joint->matE8[1][2];
    const f32 m20 = joint->matE8[2][0], m21 = joint->matE8[2][1], m22 = joint->matE8[2][2];
    const f32 tx = joint->matE8[3][0], ty = joint->matE8[3][1], tz = joint->matE8[3][2];
    for (const struct ListNode *link = weights->firstMember; link != NULL; link = link->next) {
        const struct ObjWeight *weight = (const struct ObjWeight *) link->obj;
        if (weight->weightVal > 0.0f) {
            f32 x = weight->vec20.x, y = weight->vec20.y, z = weight->vec20.z;
            f32 vx = m00 * x + m10 * y + m20 * z;
            f32 vy = m01 * x + m11 * y + m21 * z;
            f32 vz = m02 * x + m12 * y + m22 * z;
            struct ObjVertex *vertex = weight->vtx;
            vertex->pos.x += (vx + tx) * weight->weightVal;
            vertex->pos.y += (vy + ty) * weight->weightVal;
            vertex->pos.z += (vz + tz) * weight->weightVal;
        }
    }
}

/* @ 2301A0 for 0x110 */
void reset_weight_vtx(struct ObjVertex *vtx) {
    struct GdVec3f localVec;
    UNUSED u8 filler[16];

    if (sResetWeightVtxNum++ == sResetCurWeight->vtxId) { // found matching vertex
        sResetCurWeight->vtx = vtx;
        localVec.x = vtx->pos.x;
        localVec.y = vtx->pos.y;
        localVec.z = vtx->pos.z;

        gd_rotate_and_translate_vec3f(&localVec, &D_801B9EA8);
        sResetCurWeight->vec20.x = localVec.x;
        sResetCurWeight->vec20.y = localVec.y;
        sResetCurWeight->vec20.z = localVec.z;

        vtx->scaleFactor -= sResetCurWeight->weightVal;
    }
}

void reset_weight(struct ObjWeight *weight) {
    UNUSED u32 vtxCount;
    UNUSED u8 filler[4];
    struct ObjGroup *skinGroup;

    sResetCurWeight = weight;
    sResetWeightVtxNum = 0;
    if ((skinGroup = gGdSkinNet->skinGrp) != NULL) {
        // Go through every vertex in the skin group, and reset the weight if the vertex is managed by
        // the weight
        vtxCount =
            apply_to_obj_types_in_group(OBJ_TYPE_VERTICES, (applyproc_t) reset_weight_vtx, skinGroup);
    } else {
        fatal_printf("reset_weight(): Skin net has no SkinGroup");
    }

    if (weight->vtx == NULL) {
        fatal_printf("reset_weight(): Skin vertex ID %d not found", weight->vtxId);
    }
}

void reset_joint_weights(struct ObjJoint *joint) {
    struct ObjGroup *group;

    gd_inverse_mat4f(&joint->matE8, &D_801B9EA8);
    D_801B9EE8 = joint;
    if ((group = joint->weightGrp) != NULL) {
        apply_to_obj_types_in_group(OBJ_TYPE_WEIGHTS, (applyproc_t) reset_weight, group);
    }
}
