#include <PR/ultratypes.h>
#include <PR/gbi.h>

#include "macros.h"
#include "types.h"
#include "make_const_nonconst.h"

#define BUNNY_WIDTH 316
#define BUNNY_HEIGHT 228

ALIGNED8 static const Texture sBunnyArt[] = {
#include "levels/ending/bunny.rgba32.inc.c"
};

_Static_assert(sizeof(sBunnyArt) == BUNNY_WIDTH * BUNNY_HEIGHT * 4, "Unexpected RGBA32 artwork size");

// Each full tile fills the RDP's 4 KiB TMEM. Draw the partial edges without padding.
#define BUNNY_TILE(x, y, w, h)                                                                         \
    gsDPLoadTextureTile(sBunnyArt, G_IM_FMT_RGBA, G_IM_SIZ_32b, BUNNY_WIDTH, BUNNY_HEIGHT, x, y,       \
                        (x) + (w) - 1, (y) + (h) - 1, 0, G_TX_CLAMP, G_TX_CLAMP, G_TX_NOMASK,          \
                        G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD),                                          \
        gsSPTextureRectangle(((x) + 2) << 2, ((y) + 6) << 2, ((x) + 2 + (w)) << 2,                     \
                             ((y) + 6 + (h)) << 2, G_TX_RENDERTILE, (x) << 5, (y) << 5, 1 << 10,       \
                             1 << 10)

#define BUNNY_ROW(y, h)                                                                                \
    BUNNY_TILE(0, y, 64, h), BUNNY_TILE(64, y, 64, h), BUNNY_TILE(128, y, 64, h),                      \
        BUNNY_TILE(192, y, 64, h), BUNNY_TILE(256, y, 60, h)

const Gfx dl_bunny_end_screen[] = {
    gsDPPipeSync(),
    gsDPSetTexturePersp(G_TP_NONE),
    gsDPSetTextureFilter(G_TF_POINT),
    gsDPSetCombineMode(G_CC_DECALRGB, G_CC_DECALRGB),
    gsDPSetRenderMode(G_RM_OPA_SURF, G_RM_OPA_SURF2),
    BUNNY_ROW(0, 16),
    BUNNY_ROW(16, 16),
    BUNNY_ROW(32, 16),
    BUNNY_ROW(48, 16),
    BUNNY_ROW(64, 16),
    BUNNY_ROW(80, 16),
    BUNNY_ROW(96, 16),
    BUNNY_ROW(112, 16),
    BUNNY_ROW(128, 16),
    BUNNY_ROW(144, 16),
    BUNNY_ROW(160, 16),
    BUNNY_ROW(176, 16),
    BUNNY_ROW(192, 16),
    BUNNY_ROW(208, 16),
    BUNNY_ROW(224, 4),
    gsDPPipeSync(),
    gsDPSetTexturePersp(G_TP_PERSP),
    gsDPSetTextureFilter(G_TF_BILERP),
    gsSPSetGeometryMode(G_LIGHTING),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsDPSetRenderMode(G_RM_AA_ZB_OPA_SURF, G_RM_AA_ZB_OPA_SURF2),
    gsSPEndDisplayList(),
};
