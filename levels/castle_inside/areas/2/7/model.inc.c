// The two above-door paintings sit flush in openings in the mirror room walls.
// The other panels retain their 16-unit offset on both sides of the mirror.
// 0x0704A368 - 0x0704A3E8
static const Vtx inside_castle_seg7_vertex_0704A368[] = {
#include "assets/rom/generated/9bed03ba2bacdd252099.inc.c"







};

// 0x0704A3E8 - 0x0704A468
static const Vtx inside_castle_seg7_vertex_0704A3E8[] = {
#include "assets/rom/generated/954b5f18ebed6f3930ae.inc.c"







};

// 0x0704A468 - 0x0704A4E8
static const Vtx inside_castle_seg7_vertex_0704A468[] = {
#include "assets/rom/generated/86c5b790eae550439ebc.inc.c"







};

// 0x0704A4E8 - 0x0704A568
static const Vtx inside_castle_seg7_vertex_0704A4E8[] = {
#include "assets/rom/generated/04973339a5ce7fa1c303.inc.c"







};

// 0x0704A568 - 0x0704A5E8
static const Vtx inside_castle_seg7_vertex_0704A568[] = {
#include "assets/rom/generated/a91d438cf9eb8d0b78d3.inc.c"







};

// 0x0704A5E8 - 0x0704A668
static const Vtx inside_castle_seg7_vertex_0704A5E8[] = {
#include "assets/rom/generated/94eca1bcd1102bcbe999.inc.c"







};

// 0x0704A668 - 0x0704A6E8
static const Vtx inside_castle_seg7_vertex_0704A668[] = {
#include "assets/rom/generated/92396288dee1ea26bdba.inc.c"







};

// 0x0704A6E8 - 0x0704A768
static const Vtx inside_castle_seg7_vertex_0704A6E8[] = {
#include "assets/rom/generated/dec03f364fa4b6a6b2e9.inc.c"







};

// 0x0704A768 - 0x0704A7A8
static const Vtx inside_castle_seg7_vertex_0704A768[] = {
#include "assets/rom/generated/94ba7c05a6169d21911d.inc.c"



};

// 0x0704A7A8 - 0x0704A7E8
static const Vtx inside_castle_seg7_vertex_0704A7A8[] = {
#include "assets/rom/generated/083d1a927044233d0e8d.inc.c"



};

// 0x0704A7E8 - 0x0704A830
static const Gfx inside_castle_seg7_dl_0704A7E8[] = {
    gsDPSetTextureImage(G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, inside_castle_seg7_texture_0700A800),
    gsDPLoadSync(),
    gsDPLoadBlock(G_TX_LOADTILE, 0, 0, 64 * 32 - 1, CALC_DXT(64, G_IM_SIZ_16b_BYTES)),
    gsSPVertex(inside_castle_seg7_vertex_0704A368, 8, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  0,  2,  3, 0x0),
    gsSP2Triangles( 4,  5,  6, 0x0,  4,  7,  5, 0x0),
    gsSPEndDisplayList(),
};

// 0x0704A830 - 0x0704A878
static const Gfx inside_castle_seg7_dl_0704A830[] = {
    gsDPSetTextureImage(G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, inside_castle_seg7_texture_0700B800),
    gsDPLoadSync(),
    gsDPLoadBlock(G_TX_LOADTILE, 0, 0, 64 * 32 - 1, CALC_DXT(64, G_IM_SIZ_16b_BYTES)),
    gsSPVertex(inside_castle_seg7_vertex_0704A3E8, 8, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  0,  2,  3, 0x0),
    gsSP2Triangles( 4,  5,  6, 0x0,  4,  6,  7, 0x0),
    gsSPEndDisplayList(),
};

// 0x0704A878 - 0x0704A8C0
static const Gfx inside_castle_seg7_dl_0704A878[] = {
    gsDPSetTextureImage(G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, inside_castle_seg7_texture_07011800),
    gsDPLoadSync(),
    gsDPLoadBlock(G_TX_LOADTILE, 0, 0, 64 * 32 - 1, CALC_DXT(64, G_IM_SIZ_16b_BYTES)),
    gsSPVertex(inside_castle_seg7_vertex_0704A468, 8, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  0,  3,  1, 0x0),
    gsSP2Triangles( 4,  5,  6, 0x0,  4,  7,  5, 0x0),
    gsSPEndDisplayList(),
};

// 0x0704A8C0 - 0x0704A908
static const Gfx inside_castle_seg7_dl_0704A8C0[] = {
    gsDPSetTextureImage(G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, inside_castle_seg7_texture_07010800),
    gsDPLoadSync(),
    gsDPLoadBlock(G_TX_LOADTILE, 0, 0, 64 * 32 - 1, CALC_DXT(64, G_IM_SIZ_16b_BYTES)),
    gsSPVertex(inside_castle_seg7_vertex_0704A4E8, 8, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  0,  2,  3, 0x0),
    gsSP2Triangles( 4,  5,  6, 0x0,  4,  6,  7, 0x0),
    gsSPEndDisplayList(),
};

// 0x0704A908 - 0x0704A950
static const Gfx inside_castle_seg7_dl_0704A908[] = {
    gsDPSetTextureImage(G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, inside_castle_seg7_texture_0700F800),
    gsDPLoadSync(),
    gsDPLoadBlock(G_TX_LOADTILE, 0, 0, 64 * 32 - 1, CALC_DXT(64, G_IM_SIZ_16b_BYTES)),
    gsSPVertex(inside_castle_seg7_vertex_0704A568, 8, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  0,  2,  3, 0x0),
    gsSP2Triangles( 4,  5,  6, 0x0,  4,  7,  5, 0x0),
    gsSPEndDisplayList(),
};

// 0x0704A950 - 0x0704A998
static const Gfx inside_castle_seg7_dl_0704A950[] = {
    gsDPSetTextureImage(G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, inside_castle_seg7_texture_0700E800),
    gsDPLoadSync(),
    gsDPLoadBlock(G_TX_LOADTILE, 0, 0, 64 * 32 - 1, CALC_DXT(64, G_IM_SIZ_16b_BYTES)),
    gsSPVertex(inside_castle_seg7_vertex_0704A5E8, 8, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  0,  2,  3, 0x0),
    gsSP2Triangles( 4,  5,  6, 0x0,  4,  6,  7, 0x0),
    gsSPEndDisplayList(),
};

// 0x0704A998 - 0x0704A9E0
static const Gfx inside_castle_seg7_dl_0704A998[] = {
    gsDPSetTextureImage(G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, inside_castle_seg7_texture_07019800),
    gsDPLoadSync(),
    gsDPLoadBlock(G_TX_LOADTILE, 0, 0, 64 * 32 - 1, CALC_DXT(64, G_IM_SIZ_16b_BYTES)),
    gsSPVertex(inside_castle_seg7_vertex_0704A668, 8, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  0,  3,  1, 0x0),
    gsSP2Triangles( 4,  5,  6, 0x0,  4,  6,  7, 0x0),
    gsSPEndDisplayList(),
};

// 0x0704A9E0 - 0x0704AA28
static const Gfx inside_castle_seg7_dl_0704A9E0[] = {
    gsDPSetTextureImage(G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, inside_castle_seg7_texture_0701A800),
    gsDPLoadSync(),
    gsDPLoadBlock(G_TX_LOADTILE, 0, 0, 64 * 32 - 1, CALC_DXT(64, G_IM_SIZ_16b_BYTES)),
    gsSPVertex(inside_castle_seg7_vertex_0704A6E8, 8, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  0,  2,  3, 0x0),
    gsSP2Triangles( 4,  5,  6, 0x0,  4,  7,  5, 0x0),
    gsSPEndDisplayList(),
};

// 0x0704AA28 - 0x0704AA60
static const Gfx inside_castle_seg7_dl_0704AA28[] = {
    gsDPSetTextureImage(G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, inside_castle_seg7_texture_0700D800),
    gsDPLoadSync(),
    gsDPLoadBlock(G_TX_LOADTILE, 0, 0, 64 * 32 - 1, CALC_DXT(64, G_IM_SIZ_16b_BYTES)),
    gsSPVertex(inside_castle_seg7_vertex_0704A768, 4, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  0,  2,  3, 0x0),
    gsSPEndDisplayList(),
};

// 0x0704AA60 - 0x0704AA98
static const Gfx inside_castle_seg7_dl_0704AA60[] = {
    gsDPSetTextureImage(G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, inside_castle_seg7_texture_0700C800),
    gsDPLoadSync(),
    gsDPLoadBlock(G_TX_LOADTILE, 0, 0, 64 * 32 - 1, CALC_DXT(64, G_IM_SIZ_16b_BYTES)),
    gsSPVertex(inside_castle_seg7_vertex_0704A7A8, 4, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  0,  2,  3, 0x0),
    gsSPEndDisplayList(),
};

// 0x0704AA98 - 0x0704AB80
const Gfx inside_castle_seg7_dl_0704AA98[] = {
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_MODULATERGB, G_CC_MODULATERGB),
    gsSPClearGeometryMode(G_LIGHTING),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON),
    gsDPTileSync(),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 16, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 5, G_TX_NOLOD, G_TX_CLAMP, 6, G_TX_NOLOD),
    gsDPSetTileSize(0, 0, 0, (64 - 1) << G_TEXTURE_IMAGE_FRAC, (32 - 1) << G_TEXTURE_IMAGE_FRAC),
    gsSPDisplayList(inside_castle_seg7_dl_0704A7E8),
    gsSPDisplayList(inside_castle_seg7_dl_0704A830),
    gsSPDisplayList(inside_castle_seg7_dl_0704A878),
    gsSPDisplayList(inside_castle_seg7_dl_0704A8C0),
    gsSPDisplayList(inside_castle_seg7_dl_0704A908),
    gsSPDisplayList(inside_castle_seg7_dl_0704A950),
    gsDPTileSync(),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 16, 0, G_TX_RENDERTILE, 0, G_TX_WRAP | G_TX_NOMIRROR, 5, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR, 6, G_TX_NOLOD),
    gsDPSetTileSize(0, 0, 0, (64 - 1) << G_TEXTURE_IMAGE_FRAC, (32 - 1) << G_TEXTURE_IMAGE_FRAC),
    gsSPDisplayList(inside_castle_seg7_dl_0704A998),
    gsDPTileSync(),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 16, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 5, G_TX_NOLOD, G_TX_CLAMP, 6, G_TX_NOLOD),
    gsDPSetTileSize(0, 0, 0, (64 - 1) << G_TEXTURE_IMAGE_FRAC, (32 - 1) << G_TEXTURE_IMAGE_FRAC),
    gsSPDisplayList(inside_castle_seg7_dl_0704A9E0),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_OFF),
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsSPSetGeometryMode(G_LIGHTING),
    gsSPEndDisplayList(),
};

// The reflected panel disappears once the live entrance shows the snow scene.
const Gfx castle_reflected_snow_panel[] = {
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_MODULATERGB, G_CC_MODULATERGB),
    gsSPClearGeometryMode(G_LIGHTING),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON),
    gsDPTileSync(),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 16, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 5, G_TX_NOLOD, G_TX_CLAMP, 6, G_TX_NOLOD),
    gsDPSetTileSize(0, 0, 0, (64 - 1) << G_TEXTURE_IMAGE_FRAC, (32 - 1) << G_TEXTURE_IMAGE_FRAC),
    gsSPDisplayList(inside_castle_seg7_dl_0704AA28),
    gsSPDisplayList(inside_castle_seg7_dl_0704AA60),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_OFF),
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsSPSetGeometryMode(G_LIGHTING),
    gsSPEndDisplayList(),
};

// Retain the original wall UVs around the entrance. Leave the center open
// so the snow mesh can ripple inward without intersecting a backing panel.
static const Vtx castle_snow_lower[] = {
    {{{ 3180, 1408, -271 }, 0, { -32, 992 }, { 0xdd, 0xdd, 0xdd, 0xff }}},
    {{{ 3308, 1408, -271 }, 0, { 333, 992 }, { 0xdd, 0xdd, 0xdd, 0xff }}},
    {{{ 3769, 1408, -271 }, 0, { 1648, 992 }, { 0xdd, 0xdd, 0xdd, 0xff }}},
    {{{ 3897, 1408, -271 }, 0, { 2012, 992 }, { 0xdd, 0xdd, 0xdd, 0xff }}},
    {{{ 3180, 1562, -271 }, 0, { -32, 566 }, { 0xdd, 0xdd, 0xdd, 0xff }}},
    {{{ 3308, 1562, -271 }, 0, { 333, 566 }, { 0xdd, 0xdd, 0xdd, 0xff }}},
    {{{ 3769, 1562, -271 }, 0, { 1648, 566 }, { 0xdd, 0xdd, 0xdd, 0xff }}},
    {{{ 3897, 1562, -271 }, 0, { 2012, 566 }, { 0xdd, 0xdd, 0xdd, 0xff }}},
    {{{ 3180, 1766, -271 }, 0, { -32, 0 }, { 0xdd, 0xdd, 0xdd, 0xff }}},
    {{{ 3308, 1766, -271 }, 0, { 333, 0 }, { 0xdd, 0xdd, 0xdd, 0xff }}},
    {{{ 3769, 1766, -271 }, 0, { 1648, 0 }, { 0xdd, 0xdd, 0xdd, 0xff }}},
    {{{ 3897, 1766, -271 }, 0, { 2012, 0 }, { 0xdd, 0xdd, 0xdd, 0xff }}},
};

static const Vtx castle_snow_upper[] = {
    {{{ 3180, 1766, -271 }, 0, { -32, 992 }, { 0xdd, 0xdd, 0xdd, 0xff }}},
    {{{ 3308, 1766, -271 }, 0, { 333, 992 }, { 0xdd, 0xdd, 0xdd, 0xff }}},
    {{{ 3769, 1766, -271 }, 0, { 1648, 992 }, { 0xdd, 0xdd, 0xdd, 0xff }}},
    {{{ 3897, 1766, -271 }, 0, { 2012, 992 }, { 0xdd, 0xdd, 0xdd, 0xff }}},
    {{{ 3180, 2022, -271 }, 0, { -32, 264 }, { 0xdd, 0xdd, 0xdd, 0xff }}},
    {{{ 3308, 2022, -271 }, 0, { 333, 264 }, { 0xdd, 0xdd, 0xdd, 0xff }}},
    {{{ 3769, 2022, -271 }, 0, { 1648, 264 }, { 0xdd, 0xdd, 0xdd, 0xff }}},
    {{{ 3897, 2022, -271 }, 0, { 2012, 264 }, { 0xdd, 0xdd, 0xdd, 0xff }}},
    {{{ 3180, 2125, -271 }, 0, { -32, -28 }, { 0xdd, 0xdd, 0xdd, 0xff }}},
    {{{ 3308, 2125, -271 }, 0, { 333, -28 }, { 0xdd, 0xdd, 0xdd, 0xff }}},
    {{{ 3769, 2125, -271 }, 0, { 1648, -28 }, { 0xdd, 0xdd, 0xdd, 0xff }}},
    {{{ 3897, 2125, -271 }, 0, { 2012, -28 }, { 0xdd, 0xdd, 0xdd, 0xff }}},
};

const Gfx castle_snow_surround[] = {
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_MODULATERGB, G_CC_MODULATERGB),
    gsSPClearGeometryMode(G_LIGHTING),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON),
    gsDPLoadTextureBlock(inside_castle_seg7_texture_07020800, G_IM_FMT_RGBA, G_IM_SIZ_16b, 64, 32,
                         0, G_TX_CLAMP, G_TX_CLAMP, 6, 5, G_TX_NOLOD, G_TX_NOLOD),
    gsSPVertex(castle_snow_lower, 12, 0),
    gsSP2Triangles(0, 1, 5, 0, 0, 5, 4, 0),
    gsSP2Triangles(1, 2, 6, 0, 1, 6, 5, 0),
    gsSP2Triangles(2, 3, 7, 0, 2, 7, 6, 0),
    gsSP2Triangles(4, 5, 9, 0, 4, 9, 8, 0),
    gsSP2Triangles(6, 7, 11, 0, 6, 11, 10, 0),
    gsDPLoadTextureBlock(inside_castle_seg7_texture_0701F800, G_IM_FMT_RGBA, G_IM_SIZ_16b, 64, 32,
                         0, G_TX_CLAMP, G_TX_CLAMP, 6, 5, G_TX_NOLOD, G_TX_NOLOD),
    gsSPVertex(castle_snow_upper, 12, 0),
    gsSP2Triangles(0, 1, 5, 0, 0, 5, 4, 0),
    gsSP2Triangles(2, 3, 7, 0, 2, 7, 6, 0),
    gsSP2Triangles(4, 5, 9, 0, 4, 9, 8, 0),
    gsSP2Triangles(5, 6, 10, 0, 5, 10, 9, 0),
    gsSP2Triangles(6, 7, 11, 0, 6, 11, 10, 0),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_OFF),
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsSPSetGeometryMode(G_LIGHTING),
    gsSPEndDisplayList(),
};
