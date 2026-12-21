// 0x0700EF98 - 0x0700EFB0

// 0x0700EFB0 - 0x0700F0B0
static const Vtx jrb_seg7_vertex_0700EFB0[] = {
#include "assets/rom/generated/d9d68419aaff18c05560.inc.c"















};

// 0x0700F0B0 - 0x0700F190
static const Vtx jrb_seg7_vertex_0700F0B0[] = {
#include "assets/rom/generated/4093a8ecb1b235c89aee.inc.c"













};

// 0x0700F190 - 0x0700F270
static const Vtx jrb_seg7_vertex_0700F190[] = {
#include "assets/rom/generated/c252b1f888bd7c04a629.inc.c"













};

// 0x0700F270 - 0x0700F350
static const Vtx jrb_seg7_vertex_0700F270[] = {
#include "assets/rom/generated/e05b9fb31b263edb4923.inc.c"













};

// 0x0700F350 - 0x0700F440
static const Vtx jrb_seg7_vertex_0700F350[] = {
#include "assets/rom/generated/4bfb9cd07f567d6fe15c.inc.c"














};

// 0x0700F440 - 0x0700F520
static const Vtx jrb_seg7_vertex_0700F440[] = {
#include "assets/rom/generated/6531d1b764860b025bb3.inc.c"













};

// 0x0700F520 - 0x0700F600
static const Vtx jrb_seg7_vertex_0700F520[] = {
#include "assets/rom/generated/317f8c2021bee201f06c.inc.c"













};

// 0x0700F600 - 0x0700F6E0
static const Vtx jrb_seg7_vertex_0700F600[] = {
#include "assets/rom/generated/df1c881ee58ab26f5f8e.inc.c"













};

// 0x0700F6E0 - 0x0700F7C0
static const Vtx jrb_seg7_vertex_0700F6E0[] = {
#include "assets/rom/generated/72fbd025715cada6fcc7.inc.c"













};

// 0x0700F7C0 - 0x0700F8A0
static const Vtx jrb_seg7_vertex_0700F7C0[] = {
#include "assets/rom/generated/234f0133d3aa2afa9624.inc.c"













};

// 0x0700F8A0 - 0x0700F9A0
static const Vtx jrb_seg7_vertex_0700F8A0[] = {
#include "assets/rom/generated/f0f80834320b431d0dde.inc.c"















};

// 0x0700F9A0 - 0x0700FA90
static const Vtx jrb_seg7_vertex_0700F9A0[] = {
#include "assets/rom/generated/2fde7590270f5c638d00.inc.c"














};

// 0x0700FA90 - 0x0700FB30
static const Vtx jrb_seg7_vertex_0700FA90[] = {
#include "assets/rom/generated/dd5a110bb3973256d012.inc.c"









};

// 0x0700FB30 - 0x0700FE48
static const Gfx jrb_seg7_dl_0700FB30[] = {
    gsDPSetTextureImage(G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, water_09006000),
    gsDPLoadSync(),
    gsDPLoadBlock(G_TX_LOADTILE, 0, 0, 32 * 32 - 1, CALC_DXT(32, G_IM_SIZ_16b_BYTES)),
    gsSPLightColor(LIGHT_1, 0x96ffffff),
    gsSPLightColor(LIGHT_2, 0x3c6666ff),
    gsSPVertex(jrb_seg7_vertex_0700EFB0, 16, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  3,  4,  5, 0x0),
    gsSP2Triangles( 6,  7,  8, 0x0,  6,  8,  9, 0x0),
    gsSP2Triangles( 8, 10,  9, 0x0, 11, 12, 13, 0x0),
    gsSP2Triangles( 0, 14,  1, 0x0,  1, 15,  2, 0x0),
    gsSPVertex(jrb_seg7_vertex_0700F0B0, 14, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  3,  4,  5, 0x0),
    gsSP2Triangles( 3,  5,  6, 0x0,  7,  8,  9, 0x0),
    gsSP2Triangles( 7,  9, 10, 0x0, 11, 12, 13, 0x0),
    gsSPVertex(jrb_seg7_vertex_0700F190, 14, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  3,  4,  5, 0x0),
    gsSP2Triangles( 3,  5,  6, 0x0,  7,  8,  9, 0x0),
    gsSP2Triangles( 7,  9, 10, 0x0, 11, 12, 13, 0x0),
    gsSPVertex(jrb_seg7_vertex_0700F270, 14, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  3,  4,  5, 0x0),
    gsSP2Triangles( 6,  7,  8, 0x0,  6,  8,  9, 0x0),
    gsSP2Triangles( 6, 10,  7, 0x0, 11, 12, 13, 0x0),
    gsSPVertex(jrb_seg7_vertex_0700F350, 15, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  0,  2,  3, 0x0),
    gsSP2Triangles( 4,  5,  6, 0x0,  7,  8,  9, 0x0),
    gsSP2Triangles( 7,  9, 10, 0x0,  9, 11, 10, 0x0),
    gsSP1Triangle(12, 13, 14, 0x0),
    gsSPVertex(jrb_seg7_vertex_0700F440, 14, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  0,  2,  3, 0x0),
    gsSP2Triangles( 4,  5,  6, 0x0,  4,  7,  5, 0x0),
    gsSP2Triangles( 8,  9, 10, 0x0, 11, 12, 13, 0x0),
    gsSPVertex(jrb_seg7_vertex_0700F520, 14, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  1,  3,  2, 0x0),
    gsSP2Triangles( 4,  5,  6, 0x0,  4,  6,  7, 0x0),
    gsSP2Triangles( 8,  9, 10, 0x0, 11, 12, 13, 0x0),
    gsSPVertex(jrb_seg7_vertex_0700F600, 14, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  3,  4,  5, 0x0),
    gsSP2Triangles( 3,  5,  6, 0x0,  7,  8,  9, 0x0),
    gsSP2Triangles( 7,  9, 10, 0x0, 11, 12, 13, 0x0),
    gsSPVertex(jrb_seg7_vertex_0700F6E0, 14, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  3,  4,  5, 0x0),
    gsSP2Triangles( 3,  5,  6, 0x0,  7,  8,  9, 0x0),
    gsSP2Triangles( 8, 10,  9, 0x0, 11, 12, 13, 0x0),
    gsSPVertex(jrb_seg7_vertex_0700F7C0, 14, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  3,  4,  5, 0x0),
    gsSP2Triangles( 6,  7,  8, 0x0,  6,  9,  7, 0x0),
    gsSP2Triangles( 7, 10,  8, 0x0, 11, 12, 13, 0x0),
    gsSPVertex(jrb_seg7_vertex_0700F8A0, 16, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  3,  4,  5, 0x0),
    gsSP2Triangles( 6,  7,  8, 0x0,  9, 10, 11, 0x0),
    gsSP2Triangles(10, 12, 11, 0x0, 13, 14, 15, 0x0),
    gsSPVertex(jrb_seg7_vertex_0700F9A0, 15, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  0,  2,  3, 0x0),
    gsSP2Triangles( 0,  3,  4, 0x0,  5,  6,  7, 0x0),
    gsSP2Triangles( 8,  9, 10, 0x0,  8, 10, 11, 0x0),
    gsSP1Triangle(12, 13, 14, 0x0),
    gsSPVertex(jrb_seg7_vertex_0700FA90, 10, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  3,  4,  5, 0x0),
    gsSP2Triangles( 4,  6,  5, 0x0,  7,  8,  9, 0x0),
    gsSPEndDisplayList(),
};

// 0x0700FE48 - 0x0700FEB8
const Gfx jrb_seg7_dl_0700FE48[] = {
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_MODULATERGBA, G_CC_MODULATERGBA),
    gsSPClearGeometryMode(G_CULL_BACK),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON),
    gsDPTileSync(),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 8, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 5, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR, 5, G_TX_NOLOD),
    gsDPSetTileSize(0, 0, 0, (32 - 1) << G_TEXTURE_IMAGE_FRAC, (32 - 1) << G_TEXTURE_IMAGE_FRAC),
    gsSPDisplayList(jrb_seg7_dl_0700FB30),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_OFF),
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsSPSetGeometryMode(G_CULL_BACK),
    gsSPEndDisplayList(),
};

const Gfx jrb_seg7_dl_0700FE48_room_lights[] = {
    gsSPLightColor(LIGHT_1, 0x96ffffff),
    gsSPLightColor(LIGHT_2, 0x3c6666ff),
    gsSPEndDisplayList(),
};
