// Tree

// 0x0302DE10

// 0x0302DE28
ALIGNED8 static const Texture tree_seg3_texture_bubbly_left_side[] = {
#include "actors/tree/tree_left_side.rgba16.lossless_ci8.inc.c"
};

ALIGNED8 static const Texture tree_seg3_texture_bubbly_left_side_tlut[] = {
#include "actors/tree/tree_left_side.rgba16.lossless_ci8.pal"
};

// 0x0302EE28
ALIGNED8 static const Texture tree_seg3_texture_bubbly_right_side[] = {
#include "actors/tree/tree_right_side.rgba16.lossless_ci8.inc.c"
};

ALIGNED8 static const Texture tree_seg3_texture_bubbly_right_side_tlut[] = {
#include "actors/tree/tree_right_side.rgba16.lossless_ci8.pal"
};

// 0x0302FE28
static const Vtx tree_seg3_vertex_bubbly_left_side[] = {
#include "assets/rom/generated/242c0474076eaf2480f6.inc.c"


};

// 0x0302FE58
static const Vtx tree_seg3_vertex_bubbly_right_side[] = {
#include "assets/rom/generated/4828bb42657121953418.inc.c"


};

// 0x0302FE88 - 0x0302FEB8
const Gfx tree_seg3_sub_dl_bubbly_left_side[] = {
    gsDPPipeSync(),
    gsDPLoadTLUT_pal256(tree_seg3_texture_bubbly_left_side_tlut),
    gsDPSetTextureLUT(G_TT_RGBA16),
    gsDPLoadTextureBlock(tree_seg3_texture_bubbly_left_side, G_IM_FMT_CI, G_IM_SIZ_8b, 32, 64, 0, G_TX_CLAMP, G_TX_CLAMP, 5, 6, G_TX_NOLOD, G_TX_NOLOD),
    gsSPVertex(tree_seg3_vertex_bubbly_left_side, 3, 0),
    gsSP1Triangle( 0,  1,  2, 0x0),
    gsDPPipeSync(),
    gsDPSetTextureLUT(G_TT_NONE),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 8, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 6, G_TX_NOLOD, G_TX_CLAMP, 5, G_TX_NOLOD),
    gsSPEndDisplayList(),
};

// 0x0302FEB8 - 0x0302FEE8
const Gfx tree_seg3_sub_dl_bubbly_right_side[] = {
    gsDPPipeSync(),
    gsDPLoadTLUT_pal256(tree_seg3_texture_bubbly_right_side_tlut),
    gsDPSetTextureLUT(G_TT_RGBA16),
    gsDPLoadTextureBlock(tree_seg3_texture_bubbly_right_side, G_IM_FMT_CI, G_IM_SIZ_8b, 32, 64, 0, G_TX_CLAMP, G_TX_CLAMP, 5, 6, G_TX_NOLOD, G_TX_NOLOD),
    gsSPVertex(tree_seg3_vertex_bubbly_right_side, 3, 0),
    gsSP1Triangle( 0,  1,  2, 0x0),
    gsDPPipeSync(),
    gsDPSetTextureLUT(G_TT_NONE),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 8, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 6, G_TX_NOLOD, G_TX_CLAMP, 5, G_TX_NOLOD),
    gsSPEndDisplayList(),
};

// 0x0302FEE8 - 0x0302FF60
const Gfx tree_seg3_sub_dl_bubbly[] = {
    gsSPClearGeometryMode(G_LIGHTING),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON),
    gsDPTileSync(),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 8, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 6, G_TX_NOLOD, G_TX_CLAMP, 5, G_TX_NOLOD),
    gsDPSetTileSize(0, 0, 0, (32 - 1) << G_TEXTURE_IMAGE_FRAC, (64 - 1) << G_TEXTURE_IMAGE_FRAC),
    gsSPDisplayList(tree_seg3_sub_dl_bubbly_left_side),
    gsSPDisplayList(tree_seg3_sub_dl_bubbly_right_side),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_OFF),
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsSPSetGeometryMode(G_LIGHTING),
    gsSPEndDisplayList(),
};

const Gfx tree_seg3_dl_bubbly[] = {
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_DECALRGBA, G_CC_DECALRGBA),
    gsSPBranchList(tree_seg3_sub_dl_bubbly),
};
//! These shouldn't need to be separate. However, silhouette moment.
const Gfx tree_seg3_dl_bubbly_transparent[] = {
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_DECALFADEA, G_CC_DECALFADEA),
    gsSPBranchList(tree_seg3_sub_dl_bubbly),
};

// 0x0302FF60
ALIGNED8 static const Texture tree_seg3_texture_pine[] = {
#include "actors/tree/pine_tree.rgba16.lossless_ci8.inc.c"
};

ALIGNED8 static const Texture tree_seg3_texture_pine_tlut[] = {
#include "actors/tree/pine_tree.rgba16.lossless_ci8.pal"
};

// 0x03030F60
static const Vtx tree_seg3_vertex_spiky[] = {
#include "assets/rom/generated/748b9cb78ecf0a1c25be.inc.c"



};

// 0x03030FA0 - 0x03031048
const Gfx tree_seg3_sub_dl_spiky[] = {
    gsSPClearGeometryMode(G_SHADING_SMOOTH),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON),
    gsDPTileSync(),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 8, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 6, G_TX_NOLOD, G_TX_CLAMP, 5, G_TX_NOLOD),
    gsDPSetTileSize(0, 0, 0, (32 - 1) << G_TEXTURE_IMAGE_FRAC, (64 - 1) << G_TEXTURE_IMAGE_FRAC),
    gsDPPipeSync(),
    gsDPLoadTLUT_pal256(tree_seg3_texture_pine_tlut),
    gsDPSetTextureLUT(G_TT_RGBA16),
    gsDPLoadTextureBlock(tree_seg3_texture_pine, G_IM_FMT_CI, G_IM_SIZ_8b, 32, 64, 0, G_TX_CLAMP, G_TX_CLAMP, 5, 6, G_TX_NOLOD, G_TX_NOLOD),
    gsSPLightColor(LIGHT_1, 0xffffffff),
    gsSPLightColor(LIGHT_2, 0x3f3f3fff),
    gsSPVertex(tree_seg3_vertex_spiky, 4, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  0,  2,  3, 0x0),
    gsDPPipeSync(),
    gsDPSetTextureLUT(G_TT_NONE),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 8, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 6, G_TX_NOLOD, G_TX_CLAMP, 5, G_TX_NOLOD),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_OFF),
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsSPSetGeometryMode(G_SHADING_SMOOTH),
    gsSPEndDisplayList(),
};

const Gfx tree_seg3_dl_spiky[] = {
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_DECALRGBA, G_CC_DECALRGBA),
    gsSPBranchList(tree_seg3_sub_dl_spiky),
};
//! These shouldn't need to be separate. However, silhouette moment.
const Gfx tree_seg3_dl_spiky_transparent[] = {
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_DECALFADEA, G_CC_DECALFADEA),
    gsSPBranchList(tree_seg3_sub_dl_spiky),
};

// 0x03031048
ALIGNED8 static const Texture tree_seg3_texture_snowy_pine[] = {
#include "actors/tree/snowy_pine_tree.rgba16.inc.c"
};

// 0x03032088 - 0x03032130
const Gfx tree_seg3_sub_dl_snowy_pine[] = {
    gsSPClearGeometryMode(G_SHADING_SMOOTH),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON),
    gsDPTileSync(),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 8, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 6, G_TX_NOLOD, G_TX_CLAMP, 5, G_TX_NOLOD),
    gsDPSetTileSize(0, 0, 0, (32 - 1) << G_TEXTURE_IMAGE_FRAC, (64 - 1) << G_TEXTURE_IMAGE_FRAC),
    gsDPSetTextureImage(G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, tree_seg3_texture_snowy_pine),
    gsDPLoadSync(),
    gsDPLoadBlock(G_TX_LOADTILE, 0, 0, 32 * 64 - 1, CALC_DXT(32, G_IM_SIZ_16b_BYTES)),
    gsSPLightColor(LIGHT_1, 0xffffffff),
    gsSPLightColor(LIGHT_2, 0x3f3f3fff),
    gsSPVertex(tree_seg3_vertex_spiky, 4, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  0,  2,  3, 0x0),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_OFF),
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsSPSetGeometryMode(G_SHADING_SMOOTH),
    gsSPEndDisplayList(),
};

const Gfx tree_seg3_dl_snowy_pine[] = {
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_DECALRGBA, G_CC_DECALRGBA),
    gsSPBranchList(tree_seg3_sub_dl_snowy_pine),
};
//! These shouldn't need to be separate. However, silhouette moment.
const Gfx tree_seg3_dl_snowy_pine_transparent[] = {
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_DECALFADEA, G_CC_DECALFADEA),
    gsSPBranchList(tree_seg3_sub_dl_snowy_pine),
};

// 0x03032218
ALIGNED8 static const Texture tree_seg3_texture_palm[] = {
#include "actors/tree/palm_tree.rgba16.lossless_ci8.inc.c"
};

ALIGNED8 static const Texture tree_seg3_texture_palm_tlut[] = {
#include "actors/tree/palm_tree.rgba16.lossless_ci8.pal"
};

// 0x03033218
static const Vtx tree_seg3_vertex_palm[] = {
#include "assets/rom/generated/0f65466d86e09b6ab8e4.inc.c"



};

// 0x03033258 - 0x03033300
const Gfx tree_seg3_sub_dl_palm[] = {
    gsSPClearGeometryMode(G_SHADING_SMOOTH),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON),
    gsDPTileSync(),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 8, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 6, G_TX_NOLOD, G_TX_CLAMP, 5, G_TX_NOLOD),
    gsDPSetTileSize(0, 0, 0, (32 - 1) << G_TEXTURE_IMAGE_FRAC, (64 - 1) << G_TEXTURE_IMAGE_FRAC),
    gsDPPipeSync(),
    gsDPLoadTLUT_pal256(tree_seg3_texture_palm_tlut),
    gsDPSetTextureLUT(G_TT_RGBA16),
    gsDPLoadTextureBlock(tree_seg3_texture_palm, G_IM_FMT_CI, G_IM_SIZ_8b, 32, 64, 0, G_TX_CLAMP, G_TX_CLAMP, 5, 6, G_TX_NOLOD, G_TX_NOLOD),
    gsSPLightColor(LIGHT_1, 0xffffffff),
    gsSPLightColor(LIGHT_2, 0x3f3f3fff),
    gsSPVertex(tree_seg3_vertex_palm, 4, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  0,  2,  3, 0x0),
    gsDPPipeSync(),
    gsDPSetTextureLUT(G_TT_NONE),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 8, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 6, G_TX_NOLOD, G_TX_CLAMP, 5, G_TX_NOLOD),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_OFF),
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsSPSetGeometryMode(G_SHADING_SMOOTH),
    gsSPEndDisplayList(),
};

const Gfx tree_seg3_dl_palm[] = {
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_DECALRGBA, G_CC_DECALRGBA),
    gsSPBranchList(tree_seg3_sub_dl_palm),
};
//! These shouldn't need to be separate. However, silhouette moment.
const Gfx tree_seg3_dl_palm_transparent[] = {
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_DECALFADEA, G_CC_DECALFADEA),
    gsSPBranchList(tree_seg3_sub_dl_palm),
};
