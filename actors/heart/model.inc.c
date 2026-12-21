// Heart

// 0x0800D7A0
static const Vtx heart_seg8_vertex_0800D7A0[] = {
#include "assets/rom/generated/0e9f3e1c1bf614b6f3dc.inc.c"



};

// 0x0800D7E0
ALIGNED8 static const Texture heart_seg8_texture_0800D7E0[] = {
#include "actors/heart/spinning_heart.rgba16.lossless_ci8.inc.c"
};

ALIGNED8 static const Texture heart_seg8_texture_0800D7E0_tlut[] = {
#include "actors/heart/spinning_heart.rgba16.lossless_ci8.pal"
};

// 0x0800DFE0 - 0x0800E078
const Gfx heart_seg8_dl_0800DFE0[] = {
    gsDPPipeSync(),
    gsSPClearGeometryMode(G_LIGHTING | G_CULL_BACK),
    gsDPSetCombineMode(G_CC_MODULATERGBA, G_CC_MODULATERGBA),
    gsDPPipeSync(),
    gsDPLoadTLUT_pal256(heart_seg8_texture_0800D7E0_tlut),
    gsDPSetTextureLUT(G_TT_RGBA16),
    gsDPLoadTextureBlock(heart_seg8_texture_0800D7E0, G_IM_FMT_CI, G_IM_SIZ_8b, 32, 32, 0, G_TX_CLAMP, G_TX_CLAMP, 5, 5, G_TX_NOLOD, G_TX_NOLOD),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON),
    gsSPVertex(heart_seg8_vertex_0800D7A0, 4, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  0,  2,  3, 0x0),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_OFF),
    gsDPPipeSync(),
    gsDPSetTextureLUT(G_TT_NONE),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsSPSetGeometryMode(G_LIGHTING | G_CULL_BACK),
    gsSPEndDisplayList(),
};
