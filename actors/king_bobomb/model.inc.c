// King Bobomb

// // 0x05000078
// Unreferenced light group

// // Unreferenced light group

// // Unreferenced light group

// // Unreferenced light group

// // Unreferenced light group

// // 0x05000078
// ALIGNED8 static const Texture king_bobomb_seg5_texture_05000078[] = {
// #include "actors/king_bobomb/bob-omb_buddy_left_side_unused.rgba16.inc.c"
// };

// // 0x05001078
// ALIGNED8 static const Texture king_bobomb_seg5_texture_05001078[] = {
// #include "actors/king_bobomb/bob-omb_buddy_right_side_unused.rgba16.inc.c"
// };

// 0x05002078
ALIGNED8 static const Texture king_bobomb_seg5_texture_arm[] = {
#include "actors/king_bobomb/king_bob-omb_arm.rgba16.inc.c"
};

// // 0x05002878
// UNUSED ALIGNED8 static const Texture king_bobomb_seg5_texture_body_ununsed[] = {
// #include "actors/king_bobomb/king_bob-omb_body_unused.rgba16.inc.c"
// };

// 0x05004878
ALIGNED8 static const Texture king_bobomb_seg5_texture_eyes[] = {
#include "actors/king_bobomb/king_bob-omb_eyes.rgba16.inc.c"
};

// 0x05005078 - Unused
UNUSED ALIGNED8 static const Texture king_bobomb_seg5_texture_eyes_blink[] = {
#include "actors/king_bobomb/king_bob-omb_eyes_blink.rgba16.inc.c"
};

// 0x05005878
ALIGNED8 static const Texture king_bobomb_seg5_texture_hand[] = {
#include "actors/king_bobomb/king_bob-omb_hand.rgba16.lossless_ci8.inc.c"
};

ALIGNED8 static const Texture king_bobomb_seg5_texture_hand_tlut[] = {
#include "actors/king_bobomb/king_bob-omb_hand.rgba16.lossless_ci8.pal"
};

// 0x05006078
ALIGNED8 static const Texture king_bobomb_seg5_texture_crown_rim[] = {
#include "actors/king_bobomb/king_bob-omb_crown_rim.rgba16.inc.c"
};

// // 0x05006478
// UNUSED ALIGNED8 static const Texture king_bobomb_seg5_texture_buddy_body_unused[] = {
// #include "actors/king_bobomb/bob-omb_buddy_body_unused.rgba16.inc.c"
// };

// 0x05008478
ALIGNED8 static const Texture king_bobomb_seg5_texture_left_side[] = {
#include "actors/king_bobomb/king_bob-omb_left_side.rgba16.lossless_ci8.inc.c"
};

ALIGNED8 static const Texture king_bobomb_seg5_texture_left_side_tlut[] = {
#include "actors/king_bobomb/king_bob-omb_left_side.rgba16.lossless_ci8.pal"
};

// 0x05009478
ALIGNED8 static const Texture king_bobomb_seg5_texture_right_side[] = {
#include "actors/king_bobomb/king_bob-omb_right_side.rgba16.lossless_ci8.inc.c"
};

ALIGNED8 static const Texture king_bobomb_seg5_texture_right_side_tlut[] = {
#include "actors/king_bobomb/king_bob-omb_right_side.rgba16.lossless_ci8.pal"
};

// 0x0500A478
static const Vtx king_bobomb_seg5_vertex_0500A478[] = {
    {{{    23,     23,      0}, 0, { 31<<5,      0}, {0xff, 0xff, 0xff, 0xff}}},
    {{{   -22,     23,      0}, 0, {     0,      0}, {0xff, 0xff, 0xff, 0xff}}},
    {{{   -22,    -22,      0}, 0, {     0,  31<<5}, {0xff, 0xff, 0xff, 0xff}}},
    {{{    23,    -22,      0}, 0, { 31<<5,  31<<5}, {0xff, 0xff, 0xff, 0xff}}},
};

// 0x0500A4B8 - 0x0500A4F0
const Gfx king_bobomb_seg5_dl_0500A4B8[] = {
    gsDPSetTextureImage(G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, king_bobomb_seg5_texture_arm),
    gsDPLoadSync(),
    gsDPLoadBlock(G_TX_LOADTILE, 0, 0, 32 * 32 - 1, CALC_DXT(32, G_IM_SIZ_16b_BYTES)),
    gsSPVertex(king_bobomb_seg5_vertex_0500A478, 4, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  0,  2,  3, 0x0),
    gsSPEndDisplayList(),
};

// 0x0500A4F0 - 0x0500A560
const Gfx king_bobomb_seg5_dl_0500A4F0[] = {
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_MODULATERGBA, G_CC_MODULATERGBA),
    gsSPClearGeometryMode(G_LIGHTING),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON),
    gsDPTileSync(),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 8, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 5, G_TX_NOLOD, G_TX_CLAMP, 5, G_TX_NOLOD),
    gsDPSetTileSize(0, 0, 0, (32 - 1) << G_TEXTURE_IMAGE_FRAC, (32 - 1) << G_TEXTURE_IMAGE_FRAC),
    gsSPDisplayList(king_bobomb_seg5_dl_0500A4B8),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_OFF),
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsSPSetGeometryMode(G_LIGHTING),
    gsSPEndDisplayList(),
};

// 0x0500A560
static const Vtx king_bobomb_seg5_vertex_0500A560[] = {
    {{{    26,     26,      0}, 0, { 31<<5,      0}, {0xff, 0xff, 0xff, 0xff}}},
    {{{   -25,     26,      0}, 0, {     0,      0}, {0xff, 0xff, 0xff, 0xff}}},
    {{{   -25,    -25,      0}, 0, {     0,  31<<5}, {0xff, 0xff, 0xff, 0xff}}},
    {{{    26,    -25,      0}, 0, { 31<<5,  31<<5}, {0xff, 0xff, 0xff, 0xff}}},
};

// 0x0500A5A0 - 0x0500A5D8
const Gfx king_bobomb_seg5_dl_0500A5A0[] = {
    gsDPSetTextureImage(G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, king_bobomb_seg5_texture_arm),
    gsDPLoadSync(),
    gsDPLoadBlock(G_TX_LOADTILE, 0, 0, 32 * 32 - 1, CALC_DXT(32, G_IM_SIZ_16b_BYTES)),
    gsSPVertex(king_bobomb_seg5_vertex_0500A560, 4, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  0,  2,  3, 0x0),
    gsSPEndDisplayList(),
};

// 0x0500A5D8 - 0x0500A648
const Gfx king_bobomb_seg5_dl_0500A5D8[] = {
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_MODULATERGBA, G_CC_MODULATERGBA),
    gsSPClearGeometryMode(G_LIGHTING),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON),
    gsDPTileSync(),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 8, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 5, G_TX_NOLOD, G_TX_CLAMP, 5, G_TX_NOLOD),
    gsDPSetTileSize(0, 0, 0, (32 - 1) << G_TEXTURE_IMAGE_FRAC, (32 - 1) << G_TEXTURE_IMAGE_FRAC),
    gsSPDisplayList(king_bobomb_seg5_dl_0500A5A0),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_OFF),
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsSPSetGeometryMode(G_LIGHTING),
    gsSPEndDisplayList(),
};

// 0x0500A648
static const Vtx king_bobomb_seg5_vertex_0500A648[] = {
    {{{    49,     49,      0}, 0, { 31<<5,      0}, {0xff, 0xff, 0xff, 0xff}}},
    {{{   -48,     49,      0}, 0, {     0,      0}, {0xff, 0xff, 0xff, 0xff}}},
    {{{   -48,    -48,      0}, 0, {     0,  31<<5}, {0xff, 0xff, 0xff, 0xff}}},
    {{{    49,    -48,      0}, 0, { 31<<5,  31<<5}, {0xff, 0xff, 0xff, 0xff}}},
};

// 0x0500A688 - 0x0500A6C0
const Gfx king_bobomb_seg5_dl_0500A688[] = {
    gsDPPipeSync(),
    gsDPLoadTLUT_pal256(king_bobomb_seg5_texture_hand_tlut),
    gsDPSetTextureLUT(G_TT_RGBA16),
    gsDPLoadTextureBlock(king_bobomb_seg5_texture_hand, G_IM_FMT_CI, G_IM_SIZ_8b, 32, 32, 0, G_TX_CLAMP, G_TX_CLAMP, 5, 5, G_TX_NOLOD, G_TX_NOLOD),
    gsSPVertex(king_bobomb_seg5_vertex_0500A648, 4, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  0,  2,  3, 0x0),
    gsDPPipeSync(),
    gsDPSetTextureLUT(G_TT_NONE),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 8, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 5, G_TX_NOLOD, G_TX_CLAMP, 5, G_TX_NOLOD),
    gsSPEndDisplayList(),
};

// 0x0500A6C0 - 0x0500A730
const Gfx king_bobomb_seg5_dl_0500A6C0[] = {
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_MODULATERGBA, G_CC_MODULATERGBA),
    gsSPClearGeometryMode(G_LIGHTING),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON),
    gsDPTileSync(),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 8, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 5, G_TX_NOLOD, G_TX_CLAMP, 5, G_TX_NOLOD),
    gsDPSetTileSize(0, 0, 0, (32 - 1) << G_TEXTURE_IMAGE_FRAC, (32 - 1) << G_TEXTURE_IMAGE_FRAC),
    gsSPDisplayList(king_bobomb_seg5_dl_0500A688),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_OFF),
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsSPSetGeometryMode(G_LIGHTING),
    gsSPEndDisplayList(),
};

// 0x0500A730
static const Vtx king_bobomb_seg5_vertex_0500A730[] = {
    {{{    23,     23,      0}, 0, { 31<<5,      0}, {0xff, 0xff, 0xff, 0xff}}},
    {{{   -22,     23,      0}, 0, {     0,      0}, {0xff, 0xff, 0xff, 0xff}}},
    {{{   -22,    -22,      0}, 0, {     0,  31<<5}, {0xff, 0xff, 0xff, 0xff}}},
    {{{    23,    -22,      0}, 0, { 31<<5,  31<<5}, {0xff, 0xff, 0xff, 0xff}}},
};

// 0x0500A770 - 0x0500A7A8
const Gfx king_bobomb_seg5_dl_0500A770[] = {
    gsDPSetTextureImage(G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, king_bobomb_seg5_texture_arm),
    gsDPLoadSync(),
    gsDPLoadBlock(G_TX_LOADTILE, 0, 0, 32 * 32 - 1, CALC_DXT(32, G_IM_SIZ_16b_BYTES)),
    gsSPVertex(king_bobomb_seg5_vertex_0500A730, 4, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  0,  2,  3, 0x0),
    gsSPEndDisplayList(),
};

// 0x0500A7A8 - 0x0500A818
const Gfx king_bobomb_seg5_dl_0500A7A8[] = {
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_MODULATERGBA, G_CC_MODULATERGBA),
    gsSPClearGeometryMode(G_LIGHTING),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON),
    gsDPTileSync(),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 8, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 5, G_TX_NOLOD, G_TX_CLAMP, 5, G_TX_NOLOD),
    gsDPSetTileSize(0, 0, 0, (32 - 1) << G_TEXTURE_IMAGE_FRAC, (32 - 1) << G_TEXTURE_IMAGE_FRAC),
    gsSPDisplayList(king_bobomb_seg5_dl_0500A770),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_OFF),
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsSPSetGeometryMode(G_LIGHTING),
    gsSPEndDisplayList(),
};

// 0x0500A818
static const Vtx king_bobomb_seg5_vertex_0500A818[] = {
    {{{    26,     26,      0}, 0, { 31<<5,      0}, {0xff, 0xff, 0xff, 0xff}}},
    {{{   -25,     26,      0}, 0, {     0,      0}, {0xff, 0xff, 0xff, 0xff}}},
    {{{   -25,    -25,      0}, 0, {     0,  31<<5}, {0xff, 0xff, 0xff, 0xff}}},
    {{{    26,    -25,      0}, 0, { 31<<5,  31<<5}, {0xff, 0xff, 0xff, 0xff}}},
};

// 0x0500A858 - 0x0500A890
const Gfx king_bobomb_seg5_dl_0500A858[] = {
    gsDPSetTextureImage(G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, king_bobomb_seg5_texture_arm),
    gsDPLoadSync(),
    gsDPLoadBlock(G_TX_LOADTILE, 0, 0, 32 * 32 - 1, CALC_DXT(32, G_IM_SIZ_16b_BYTES)),
    gsSPVertex(king_bobomb_seg5_vertex_0500A818, 4, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  0,  2,  3, 0x0),
    gsSPEndDisplayList(),
};

// 0x0500A890 - 0x0500A900
const Gfx king_bobomb_seg5_dl_0500A890[] = {
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_MODULATERGBA, G_CC_MODULATERGBA),
    gsSPClearGeometryMode(G_LIGHTING),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON),
    gsDPTileSync(),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 8, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 5, G_TX_NOLOD, G_TX_CLAMP, 5, G_TX_NOLOD),
    gsDPSetTileSize(0, 0, 0, (32 - 1) << G_TEXTURE_IMAGE_FRAC, (32 - 1) << G_TEXTURE_IMAGE_FRAC),
    gsSPDisplayList(king_bobomb_seg5_dl_0500A858),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_OFF),
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsSPSetGeometryMode(G_LIGHTING),
    gsSPEndDisplayList(),
};

// 0x0500A900
static const Vtx king_bobomb_seg5_vertex_0500A900[] = {
    {{{    49,     49,      0}, 0, { 31<<5,      0}, {0xff, 0xff, 0xff, 0xff}}},
    {{{   -48,     49,      0}, 0, {     0,      0}, {0xff, 0xff, 0xff, 0xff}}},
    {{{   -48,    -48,      0}, 0, {     0,  31<<5}, {0xff, 0xff, 0xff, 0xff}}},
    {{{    49,    -48,      0}, 0, { 31<<5,  31<<5}, {0xff, 0xff, 0xff, 0xff}}},
};

// 0x0500A940 - 0x0500A978
const Gfx king_bobomb_seg5_dl_0500A940[] = {
    gsDPPipeSync(),
    gsDPLoadTLUT_pal256(king_bobomb_seg5_texture_hand_tlut),
    gsDPSetTextureLUT(G_TT_RGBA16),
    gsDPLoadTextureBlock(king_bobomb_seg5_texture_hand, G_IM_FMT_CI, G_IM_SIZ_8b, 32, 32, 0, G_TX_CLAMP, G_TX_CLAMP, 5, 5, G_TX_NOLOD, G_TX_NOLOD),
    gsSPVertex(king_bobomb_seg5_vertex_0500A900, 4, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  0,  2,  3, 0x0),
    gsDPPipeSync(),
    gsDPSetTextureLUT(G_TT_NONE),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 8, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 5, G_TX_NOLOD, G_TX_CLAMP, 5, G_TX_NOLOD),
    gsSPEndDisplayList(),
};

// 0x0500A978 - 0x0500A9E8
const Gfx king_bobomb_seg5_dl_0500A978[] = {
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_MODULATERGBA, G_CC_MODULATERGBA),
    gsSPClearGeometryMode(G_LIGHTING),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON),
    gsDPTileSync(),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 8, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 5, G_TX_NOLOD, G_TX_CLAMP, 5, G_TX_NOLOD),
    gsDPSetTileSize(0, 0, 0, (32 - 1) << G_TEXTURE_IMAGE_FRAC, (32 - 1) << G_TEXTURE_IMAGE_FRAC),
    gsSPDisplayList(king_bobomb_seg5_dl_0500A940),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_OFF),
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsSPSetGeometryMode(G_LIGHTING),
    gsSPEndDisplayList(),
};

// 0x0500A9E8

// 0x0500AA00
static const Vtx king_bobomb_seg5_vertex_0500AA00[] = {
#include "assets/rom/generated/f96909dfd39d9e4a9c81.inc.c"















};

// 0x0500AB00
static const Vtx king_bobomb_seg5_vertex_0500AB00[] = {
#include "assets/rom/generated/18e24bc3a19b5b7b9144.inc.c"











};

// 0x0500ABC0 - 0x0500AD08
const Gfx king_bobomb_seg5_dl_0500ABC0[] = {
    gsSPLightColor(LIGHT_1, 0xdead23ff),
    gsSPLightColor(LIGHT_2, 0x6f5611ff),
    gsSPVertex(king_bobomb_seg5_vertex_0500AA00, 16, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  0,  3,  1, 0x0),
    gsSP2Triangles( 1,  4,  5, 0x0,  1,  5,  6, 0x0),
    gsSP2Triangles( 1,  7,  2, 0x0,  1,  8,  7, 0x0),
    gsSP2Triangles( 1,  9,  8, 0x0,  1,  6,  9, 0x0),
    gsSP2Triangles( 1, 10,  4, 0x0,  1,  3, 10, 0x0),
    gsSP2Triangles(11, 12,  7, 0x0, 11,  7,  8, 0x0),
    gsSP2Triangles( 7, 12,  0, 0x0,  7,  0,  2, 0x0),
    gsSP2Triangles( 9, 11,  8, 0x0, 10,  5,  4, 0x0),
    gsSP2Triangles( 9, 13, 11, 0x0, 14, 13,  9, 0x0),
    gsSP2Triangles(14,  9,  6, 0x0, 14,  6,  5, 0x0),
    gsSP2Triangles(14,  5, 15, 0x0, 10, 15,  5, 0x0),
    gsSPVertex(king_bobomb_seg5_vertex_0500AB00, 12, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  0,  2,  3, 0x0),
    gsSP2Triangles( 3,  4,  0, 0x0,  2,  5,  6, 0x0),
    gsSP2Triangles( 2,  6,  3, 0x0,  2,  1,  7, 0x0),
    gsSP2Triangles( 7,  5,  2, 0x0,  8,  4,  3, 0x0),
    gsSP2Triangles( 8,  3,  6, 0x0,  6,  9,  8, 0x0),
    gsSP2Triangles( 7, 10,  5, 0x0,  5, 10, 11, 0x0),
    gsSP2Triangles(11,  6,  5, 0x0, 11,  9,  6, 0x0),
    gsSPEndDisplayList(),
};

// 0x0500AD08 - 0x0500AD38
const Gfx king_bobomb_seg5_dl_0500AD08[] = {
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsSPDisplayList(king_bobomb_seg5_dl_0500ABC0),
    gsSPEndDisplayList(),
};

// 0x0500AD38

// 0x0500AD50
static const Vtx king_bobomb_seg5_vertex_0500AD50[] = {
#include "assets/rom/generated/96f4baa65390fad0b7d2.inc.c"















};

// 0x0500AE50
static const Vtx king_bobomb_seg5_vertex_0500AE50[] = {
#include "assets/rom/generated/2c5643fef78c312dbe04.inc.c"












};

// 0x0500AF20 - 0x0500B068
const Gfx king_bobomb_seg5_dl_0500AF20[] = {
    gsSPLightColor(LIGHT_1, 0xde9e20ff),
    gsSPLightColor(LIGHT_2, 0x6f4f10ff),
    gsSPVertex(king_bobomb_seg5_vertex_0500AD50, 16, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  0,  3,  1, 0x0),
    gsSP2Triangles( 1,  4,  5, 0x0,  1,  5,  2, 0x0),
    gsSP2Triangles( 1,  3,  6, 0x0,  1,  6,  7, 0x0),
    gsSP2Triangles( 1,  8,  4, 0x0,  1,  9,  8, 0x0),
    gsSP2Triangles( 1, 10,  9, 0x0,  1,  7, 10, 0x0),
    gsSP2Triangles( 8, 11,  5, 0x0,  8,  9, 12, 0x0),
    gsSP2Triangles( 8, 12, 11, 0x0,  8,  5,  4, 0x0),
    gsSP2Triangles(10, 12,  9, 0x0,  6,  3,  0, 0x0),
    gsSP2Triangles(10, 13, 14, 0x0, 10,  7, 13, 0x0),
    gsSP2Triangles(10, 14, 12, 0x0,  6, 13,  7, 0x0),
    gsSP1Triangle( 6,  0, 15, 0x0),
    gsSPVertex(king_bobomb_seg5_vertex_0500AE50, 13, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  0,  2,  3, 0x0),
    gsSP2Triangles( 1,  0,  4, 0x0,  0,  3,  5, 0x0),
    gsSP2Triangles( 0,  5,  6, 0x0,  6,  4,  0, 0x0),
    gsSP2Triangles( 7,  5,  3, 0x0,  8,  5,  7, 0x0),
    gsSP2Triangles( 3,  9,  7, 0x0,  3,  2,  9, 0x0),
    gsSP2Triangles(10,  9,  2, 0x0,  1,  4, 11, 0x0),
    gsSP2Triangles( 2, 12, 10, 0x0,  2,  1, 12, 0x0),
    gsSP1Triangle(11, 12,  1, 0x0),
    gsSPEndDisplayList(),
};

// 0x0500B068 - 0x0500B098
const Gfx king_bobomb_seg5_dl_0500B068[] = {
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsSPDisplayList(king_bobomb_seg5_dl_0500AF20),
    gsSPEndDisplayList(),
};

// 0x0500B098
static const Vtx king_bobomb_seg5_vertex_body_left_side[] = {
#include "assets/rom/generated/7652541c8096fbd3c214.inc.c"



};

// 0x0500B0D8
static const Vtx king_bobomb_seg5_vertex_body_right_side[] = {
#include "assets/rom/generated/c5ed24d010348507558c.inc.c"



};

// 0x0500B118 - 0x0500B150
const Gfx king_bobomb_seg5_sub_dl_body_left_side[] = {
    gsDPPipeSync(),
    gsDPLoadTLUT_pal256(king_bobomb_seg5_texture_left_side_tlut),
    gsDPSetTextureLUT(G_TT_RGBA16),
    gsDPLoadTextureBlock(king_bobomb_seg5_texture_left_side, G_IM_FMT_CI, G_IM_SIZ_8b, 32, 64, 0, G_TX_CLAMP, G_TX_CLAMP, 5, 6, G_TX_NOLOD, G_TX_NOLOD),
    gsSPVertex(king_bobomb_seg5_vertex_body_left_side, 4, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  0,  3,  1, 0x0),
    gsDPPipeSync(),
    gsDPSetTextureLUT(G_TT_NONE),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 8, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 6, G_TX_NOLOD, G_TX_CLAMP, 5, G_TX_NOLOD),
    gsSPEndDisplayList(),
};

// 0x0500B150 - 0x0500B188
const Gfx king_bobomb_seg5_sub_dl_body_right_side[] = {
    gsDPPipeSync(),
    gsDPLoadTLUT_pal256(king_bobomb_seg5_texture_right_side_tlut),
    gsDPSetTextureLUT(G_TT_RGBA16),
    gsDPLoadTextureBlock(king_bobomb_seg5_texture_right_side, G_IM_FMT_CI, G_IM_SIZ_8b, 32, 64, 0, G_TX_CLAMP, G_TX_CLAMP, 5, 6, G_TX_NOLOD, G_TX_NOLOD),
    gsSPVertex(king_bobomb_seg5_vertex_body_right_side, 4, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  0,  3,  1, 0x0),
    gsDPPipeSync(),
    gsDPSetTextureLUT(G_TT_NONE),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 8, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 6, G_TX_NOLOD, G_TX_CLAMP, 5, G_TX_NOLOD),
    gsSPEndDisplayList(),
};

// 0x0500B188 - 0x0500B200
const Gfx king_bobomb_seg5_dl_body[] = {
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_MODULATERGBA, G_CC_MODULATERGBA),
    gsSPClearGeometryMode(G_LIGHTING),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON),
    gsDPTileSync(),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 8, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 6, G_TX_NOLOD, G_TX_CLAMP, 5, G_TX_NOLOD),
    gsDPSetTileSize(0, 0, 0, (32 - 1) << G_TEXTURE_IMAGE_FRAC, (64 - 1) << G_TEXTURE_IMAGE_FRAC),
    gsSPDisplayList(king_bobomb_seg5_sub_dl_body_left_side),
    gsSPDisplayList(king_bobomb_seg5_sub_dl_body_right_side),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_OFF),
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsSPSetGeometryMode(G_LIGHTING),
    gsSPEndDisplayList(),
};

// 0x0500B200

// 0x0500B218
static const Vtx king_bobomb_seg5_vertex_eyes[] = {
#include "assets/rom/generated/da51e4d623fec5105670.inc.c"





};

const Gfx king_bobomb_seg5_dl_eyes_start_dl[] = {
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_DECALRGBA, G_CC_DECALRGBA),
    gsSPClearGeometryMode(G_LIGHTING),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON),
    gsDPTileSync(),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 8, 0, G_TX_RENDERTILE, 0, G_TX_WRAP | G_TX_NOMIRROR, 5, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR, 5, G_TX_NOLOD),
    gsDPSetTileSize(0, 0, 0, (32 - 1) << G_TEXTURE_IMAGE_FRAC, (32 - 1) << G_TEXTURE_IMAGE_FRAC),
    gsSPEndDisplayList(),
};

const Gfx king_bobomb_seg5_dl_eyes_end_dl[] = {
    gsSPLightColor(LIGHT_1, 0xffffffff),
    gsSPLightColor(LIGHT_2, 0x3f3f3fff),
    gsSPVertex(king_bobomb_seg5_vertex_eyes, 6, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  3,  2,  4, 0x0),
    gsSP2Triangles( 2,  3,  0, 0x0,  4,  5,  3, 0x0),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_OFF),
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsSPSetGeometryMode(G_LIGHTING),
    gsSPEndDisplayList(),
};

const Gfx king_bobomb_seg5_dl_eyes[] = {
    gsSPDisplayList(king_bobomb_seg5_dl_eyes_start_dl),
    gsDPSetTextureImage(G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, king_bobomb_seg5_texture_eyes),
    gsDPLoadSync(),
    gsDPLoadBlock(G_TX_LOADTILE, 0, 0, 32 * 32 - 1, CALC_DXT(32, G_IM_SIZ_16b_BYTES)),
    gsSPDisplayList(king_bobomb_seg5_dl_eyes_end_dl),
    gsSPEndDisplayList(),
};

const Gfx king_bobomb_seg5_dl_eyes_blink[] = {
    gsSPDisplayList(king_bobomb_seg5_dl_eyes_start_dl),
    gsDPSetTextureImage(G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, king_bobomb_seg5_texture_eyes_blink),
    gsDPLoadSync(),
    gsDPLoadBlock(G_TX_LOADTILE, 0, 0, 32 * 32 - 1, CALC_DXT(32, G_IM_SIZ_16b_BYTES)),
    gsSPDisplayList(king_bobomb_seg5_dl_eyes_end_dl),
    gsSPEndDisplayList(),
};

// 0x0500B330

// 0x0500B348
static const Vtx king_bobomb_seg5_vertex_0500B348[] = {
#include "assets/rom/generated/dbdbb2bbaef022600746.inc.c"







};

// 0x0500B3C8 - 0x0500B418
const Gfx king_bobomb_seg5_dl_0500B3C8[] = {
    gsSPLightColor(LIGHT_1, 0xffffffff),
    gsSPLightColor(LIGHT_2, 0x7f7f7fff),
    gsSPVertex(king_bobomb_seg5_vertex_0500B348, 8, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  2,  3,  4, 0x0),
    gsSP2Triangles( 2,  4,  5, 0x0,  2,  5,  0, 0x0),
    gsSP2Triangles( 0,  6,  7, 0x0,  0,  7,  1, 0x0),
    gsSPEndDisplayList(),
};

// 0x0500B418 - 0x0500B458
const Gfx king_bobomb_seg5_dl_0500B418[] = {
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsSPClearGeometryMode(G_CULL_BACK),
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsSPDisplayList(king_bobomb_seg5_dl_0500B3C8),
    gsSPSetGeometryMode(G_CULL_BACK),
    gsSPEndDisplayList(),
};

// 0x0500B458

// 0x0500B470
static const Vtx king_bobomb_seg5_vertex_0500B470[] = {
#include "assets/rom/generated/c778259fd1c2c69a66cc.inc.c"















};

// 0x0500B570
static const Vtx king_bobomb_seg5_vertex_0500B570[] = {
#include "assets/rom/generated/eb1091559a6e9982b34c.inc.c"







};

// 0x0500B5F0 - 0x0500B6C0
const Gfx king_bobomb_seg5_dl_0500B5F0[] = {
    gsDPSetTextureImage(G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, king_bobomb_seg5_texture_crown_rim),
    gsDPLoadSync(),
    gsDPLoadBlock(G_TX_LOADTILE, 0, 0, 16 * 32 - 1, CALC_DXT(16, G_IM_SIZ_16b_BYTES)),
    gsSPLightColor(LIGHT_1, 0xffffffff),
    gsSPLightColor(LIGHT_2, 0x7f7f7fff),
    gsSPVertex(king_bobomb_seg5_vertex_0500B470, 16, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  3,  4,  0, 0x0),
    gsSP2Triangles( 0,  2,  3, 0x0,  5,  4,  3, 0x0),
    gsSP2Triangles( 5,  3,  6, 0x0,  7,  8,  9, 0x0),
    gsSP2Triangles( 9, 10,  7, 0x0,  7, 11,  8, 0x0),
    gsSP2Triangles(12, 13,  8, 0x0,  8, 11, 12, 0x0),
    gsSP2Triangles(12, 14, 13, 0x0, 13, 14, 15, 0x0),
    gsSPVertex(king_bobomb_seg5_vertex_0500B570, 8, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  0,  3,  1, 0x0),
    gsSP2Triangles( 4,  5,  1, 0x0,  1,  3,  4, 0x0),
    gsSP2Triangles( 4,  6,  5, 0x0,  5,  6,  7, 0x0),
    gsSPEndDisplayList(),
};

// 0x0500B6C0 - 0x0500B730
const Gfx king_bobomb_seg5_dl_0500B6C0[] = {
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_MODULATERGB, G_CC_MODULATERGB),
    gsSPClearGeometryMode(G_CULL_BACK),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON),
    gsDPTileSync(),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 4, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 5, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR, 4, G_TX_NOLOD),
    gsDPSetTileSize(0, 0, 0, (16 - 1) << G_TEXTURE_IMAGE_FRAC, (32 - 1) << G_TEXTURE_IMAGE_FRAC),
    gsSPDisplayList(king_bobomb_seg5_dl_0500B5F0),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_OFF),
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsSPSetGeometryMode(G_CULL_BACK),
    gsSPEndDisplayList(),
};
