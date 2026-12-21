// 0x07009B78 - 0x07009B90

// 0x07009B90 - 0x07009C70
static const Vtx wdw_seg7_vertex_07009B90[] = {
#include "assets/rom/generated/ca2bc8374b4317259713.inc.c"













};

// 0x07009C70 - 0x07009D50
static const Vtx wdw_seg7_vertex_07009C70[] = {
#include "assets/rom/generated/c01b7d29956b774aac1f.inc.c"













};

// 0x07009D50 - 0x07009E40
static const Vtx wdw_seg7_vertex_07009D50[] = {
#include "assets/rom/generated/9a5886ced57f919f9424.inc.c"














};

// 0x07009E40 - 0x07009EB0
static const Vtx wdw_seg7_vertex_07009E40[] = {
#include "assets/rom/generated/73864676b338aa8922ec.inc.c"






};

// 0x07009EB0 - 0x07009FB0
static const Vtx wdw_seg7_vertex_07009EB0[] = {
#include "assets/rom/generated/4fb9738048d7f7b9be11.inc.c"















};

// 0x07009FB0 - 0x0700A0D0
extern const Texture grass_09000000_tlut[];

static const Gfx wdw_seg7_dl_07009FB0[] = {
    gsDPPipeSync(),
    gsDPLoadTLUT_pal256(grass_09000000_tlut),
    gsDPSetTextureLUT(G_TT_RGBA16),
    gsDPLoadTextureBlock(grass_09000000, G_IM_FMT_CI, G_IM_SIZ_8b, 32, 32, 0, G_TX_WRAP | G_TX_NOMIRROR, G_TX_WRAP | G_TX_NOMIRROR, 5, 5, G_TX_NOLOD, G_TX_NOLOD),
    gsSPLightColor(LIGHT_1, 0xffffffff),
    gsSPLightColor(LIGHT_2, 0x999999ff),
    gsSPVertex(wdw_seg7_vertex_07009B90, 14, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  0,  3,  1, 0x0),
    gsSP2Triangles( 4,  5,  6, 0x0,  4,  7,  5, 0x0),
    gsSP2Triangles( 8,  9, 10, 0x0, 10, 11,  8, 0x0),
    gsSP2Triangles(10, 12, 11, 0x0, 10, 13, 12, 0x0),
    gsSPVertex(wdw_seg7_vertex_07009C70, 14, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  3,  0,  2, 0x0),
    gsSP2Triangles( 4,  5,  6, 0x0,  5,  7,  6, 0x0),
    gsSP2Triangles( 8,  9, 10, 0x0, 10, 11,  8, 0x0),
    gsSP2Triangles( 8, 12,  9, 0x0,  8, 13, 12, 0x0),
    gsSPVertex(wdw_seg7_vertex_07009D50, 15, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  3,  4,  5, 0x0),
    gsSP2Triangles( 3,  5,  6, 0x0,  7,  8,  9, 0x0),
    gsSP2Triangles( 7,  9, 10, 0x0, 11, 12, 13, 0x0),
    gsSP1Triangle(11, 14, 12, 0x0),
    gsSPVertex(wdw_seg7_vertex_07009E40, 7, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  3,  4,  5, 0x0),
    gsSP1Triangle( 0,  2,  6, 0x0),

    gsDPPipeSync(),
    gsDPSetTextureLUT(G_TT_NONE),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 8, 0, G_TX_RENDERTILE, 0, G_TX_WRAP | G_TX_NOMIRROR, 5, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR, 5, G_TX_NOLOD),
    gsDPSetTileSize(0, 0, 0, (32 - 1) << G_TEXTURE_IMAGE_FRAC, (32 - 1) << G_TEXTURE_IMAGE_FRAC),
    gsSPEndDisplayList(),
};

// 0x0700A0D0 - 0x0700A138
extern const Texture grass_0900A000_tlut[];

static const Gfx wdw_seg7_dl_0700A0D0[] = {
    gsDPPipeSync(),
    gsDPLoadTLUT_pal256(grass_0900A000_tlut),
    gsDPSetTextureLUT(G_TT_RGBA16),
    gsDPLoadTextureBlock(grass_0900A000, G_IM_FMT_CI, G_IM_SIZ_8b, 32, 32, 0, G_TX_WRAP | G_TX_NOMIRROR, G_TX_WRAP | G_TX_NOMIRROR, 5, 5, G_TX_NOLOD, G_TX_NOLOD),
    gsSPVertex(wdw_seg7_vertex_07009EB0, 16, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  3,  4,  5, 0x0),
    gsSP2Triangles( 3,  6,  4, 0x0,  7,  8,  9, 0x0),
    gsSP2Triangles( 7, 10,  8, 0x0, 11, 12, 13, 0x0),
    gsSP2Triangles(11, 13, 14, 0x0,  0, 15,  1, 0x0),

    gsDPPipeSync(),
    gsDPSetTextureLUT(G_TT_NONE),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 8, 0, G_TX_RENDERTILE, 0, G_TX_WRAP | G_TX_NOMIRROR, 5, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR, 5, G_TX_NOLOD),
    gsDPSetTileSize(0, 0, 0, (32 - 1) << G_TEXTURE_IMAGE_FRAC, (32 - 1) << G_TEXTURE_IMAGE_FRAC),
    gsSPEndDisplayList(),
};

// 0x0700A138 - 0x0700A1B0
const Gfx wdw_seg7_dl_0700A138[] = {
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_MODULATERGBA, G_CC_MODULATERGBA),
    gsSPClearGeometryMode(G_CULL_BACK | G_SHADING_SMOOTH),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON),
    gsDPTileSync(),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 8, 0, G_TX_RENDERTILE, 0, G_TX_WRAP | G_TX_NOMIRROR, 5, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR, 5, G_TX_NOLOD),
    gsDPSetTileSize(0, 0, 0, (32 - 1) << G_TEXTURE_IMAGE_FRAC, (32 - 1) << G_TEXTURE_IMAGE_FRAC),
    gsSPDisplayList(wdw_seg7_dl_07009FB0),
    gsSPDisplayList(wdw_seg7_dl_0700A0D0),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_OFF),
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsSPSetGeometryMode(G_CULL_BACK | G_SHADING_SMOOTH),
    gsSPEndDisplayList(),
};

static const Vtx wdw_distant_fence_vertices_0[] = {
    {{{-1023, 1280, 1249}, 0, {5844, -4376}, {0, 0, 127, 255}}},
    {{{-3839, 1152, 1249}, 0, {478, 1500}, {0, 0, 127, 255}}},
    {{{-1023, 1152, 1249}, 0, {6100, -4120}, {0, 0, 127, 255}}},
    {{{-3839, 1280, 1249}, 0, {224, 1244}, {0, 0, 127, 255}}},
    {{{-286, 1152, -511}, 0, {3546, -1566}, {127, 0, 0, 255}}},
    {{{-286, 1280, 1152}, 0, {224, 1244}, {127, 0, 0, 255}}},
    {{{-286, 1152, 1152}, 0, {480, 1500}, {127, 0, 0, 255}}},
    {{{-286, 1280, -511}, 0, {3290, -1820}, {127, 0, 0, 255}}},
    {{{3584, 3072, -3839}, 0, {2012, -714}, {0, 127, 0, 255}}},
    {{{3482, 3072, -3839}, 0, {1842, -884}, {0, 127, 0, 255}}},
    {{{3482, 3072, -2713}, 0, {0, 990}, {0, 127, 0, 255}}},
    {{{3584, 3072, -2815}, 0, {308, 990}, {0, 127, 0, 255}}},
    {{{4608, 3072, -2815}, 0, {2012, 2692}, {0, 127, 0, 255}}},
    {{{4608, 3072, -2713}, 0, {1842, 2862}, {0, 127, 0, 255}}},
    {{{3482, 0, -2713}, 0, {480, 1498}, {0, 0, 127, 255}}},
    {{{4608, 0, -2713}, 0, {2352, -372}, {0, 0, 127, 255}}},
    {{{4608, 3072, -2713}, 0, {-2756, -5482}, {0, 0, 127, 255}}},
    {{{3482, 3072, -2713}, 0, {-4630, -3610}, {0, 0, 127, 255}}},
    {{{3482, 0, -3839}, 0, {-370, 2350}, {129, 0, 0, 255}}},
    {{{3482, 0, -2713}, 0, {1500, 480}, {129, 0, 0, 255}}},
    {{{3482, 3072, -3839}, 0, {-5480, -2758}, {129, 0, 0, 255}}},
    {{{3482, 3072, -2713}, 0, {-3606, -4632}, {129, 0, 0, 255}}},
    {{{1229, 2304, -2175}, 0, {-1026, 2902}, {127, 0, 0, 255}}},
    {{{1229, 2304, -1279}, 0, {762, 2902}, {127, 0, 0, 255}}},
    {{{1229, 205, -1279}, 0, {762, 7092}, {127, 0, 0, 255}}},
    {{{1229, 205, -2175}, 0, {-1026, 7092}, {127, 0, 0, 255}}},
};

static const Vtx wdw_distant_fence_vertices_1[] = {
    {{{589, 3584, -2226}, 0, {-414, -160}, {0, 0, 129, 255}}},
    {{{1229, 2304, -2226}, 0, {862, 2394}, {0, 0, 129, 255}}},
    {{{589, 2304, -2226}, 0, {-414, 2394}, {0, 0, 129, 255}}},
    {{{1229, 2304, -1228}, 0, {864, 2902}, {127, 0, 0, 255}}},
    {{{1229, 2304, -2226}, 0, {-1128, 2902}, {127, 0, 0, 255}}},
    {{{1229, 3584, -2226}, 0, {-1128, 348}, {127, 0, 0, 255}}},
    {{{1229, 3584, -1228}, 0, {864, 348}, {127, 0, 0, 255}}},
    {{{1229, 2304, -1228}, 0, {864, 2648}, {0, 0, 127, 255}}},
    {{{1229, 3584, -1228}, 0, {864, 94}, {0, 0, 127, 255}}},
    {{{589, 3584, -1228}, 0, {-412, 94}, {0, 0, 127, 255}}},
    {{{589, 2304, -1228}, 0, {-412, 2648}, {0, 0, 127, 255}}},
    {{{589, 2304, -1228}, 0, {864, 2648}, {129, 0, 0, 255}}},
    {{{589, 3584, -2226}, 0, {-1128, 94}, {129, 0, 0, 255}}},
    {{{589, 2304, -2226}, 0, {-1128, 2648}, {129, 0, 0, 255}}},
    {{{589, 3584, -1228}, 0, {864, 94}, {129, 0, 0, 255}}},
    {{{1229, 3584, -2226}, 0, {1116, -876}, {0, 127, 0, 255}}},
    {{{589, 3584, -2226}, 0, {-158, -876}, {0, 127, 0, 255}}},
    {{{589, 3584, -1228}, 0, {-158, 1114}, {0, 127, 0, 255}}},
    {{{1229, 3584, -2226}, 0, {862, -160}, {0, 0, 129, 255}}},
    {{{1229, 3584, -1228}, 0, {1116, 1114}, {0, 127, 0, 255}}},
};

static const Gfx wdw_distant_fence_panel_dl[] = {
    gsDPPipeSync(),
    gsDPLoadTLUT_pal256(grass_09000000_tlut),
    gsDPSetTextureLUT(G_TT_RGBA16),
    gsDPLoadTextureBlock(grass_09000000, G_IM_FMT_CI, G_IM_SIZ_8b, 32, 32, 0, G_TX_WRAP | G_TX_NOMIRROR, G_TX_WRAP | G_TX_NOMIRROR, 5, 5, G_TX_NOLOD, G_TX_NOLOD),
    gsSPLightColor(LIGHT_1, 0xffffffff),
    gsSPLightColor(LIGHT_2, 0x999999ff),
    gsSPVertex(wdw_distant_fence_vertices_0, 26, 0),
    gsSP2Triangles(0, 1, 2, 0, 0, 3, 1, 0),
    gsSP2Triangles(4, 5, 6, 0, 4, 7, 5, 0),
    gsSP2Triangles(8, 9, 10, 0, 10, 11, 8, 0),
    gsSP2Triangles(10, 12, 11, 0, 10, 13, 12, 0),
    gsSP2Triangles(14, 15, 16, 0, 17, 14, 16, 0),
    gsSP2Triangles(18, 19, 20, 0, 19, 21, 20, 0),
    gsSP2Triangles(22, 23, 24, 0, 24, 25, 22, 0),
    gsSPVertex(wdw_distant_fence_vertices_1, 20, 0),
    gsSP2Triangles(0, 1, 2, 0, 3, 4, 5, 0),
    gsSP2Triangles(3, 5, 6, 0, 7, 8, 9, 0),
    gsSP2Triangles(7, 9, 10, 0, 11, 12, 13, 0),
    gsSP1Triangle(11, 14, 12, 0),
    gsSP2Triangles(15, 16, 17, 0, 0, 18, 1, 0),
    gsSP1Triangle(15, 17, 19, 0),

    gsDPPipeSync(),
    gsDPSetTextureLUT(G_TT_NONE),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 8, 0, G_TX_RENDERTILE, 0, G_TX_WRAP | G_TX_NOMIRROR, 5, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR, 5, G_TX_NOLOD),
    gsDPSetTileSize(0, 0, 0, (32 - 1) << G_TEXTURE_IMAGE_FRAC, (32 - 1) << G_TEXTURE_IMAGE_FRAC),
    gsSPEndDisplayList(),
};

const Gfx wdw_distant_fence_dl[] = {
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_MODULATERGBA, G_CC_MODULATERGBA),
    gsSPClearGeometryMode(G_CULL_BACK | G_SHADING_SMOOTH),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON),
    gsDPTileSync(),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 8, 0, G_TX_RENDERTILE, 0, G_TX_WRAP | G_TX_NOMIRROR, 5, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR, 5, G_TX_NOLOD),
    gsDPSetTileSize(0, 0, 0, (32 - 1) << G_TEXTURE_IMAGE_FRAC, (32 - 1) << G_TEXTURE_IMAGE_FRAC),
    gsSPDisplayList(wdw_distant_fence_panel_dl),
    gsSPDisplayList(wdw_seg7_dl_0700A0D0),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_OFF),
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsSPSetGeometryMode(G_CULL_BACK | G_SHADING_SMOOTH),
    gsSPEndDisplayList(),
};
