// Bowser Flame
// CI8 data is generated from the original RGBA16 PNGs into the build directory.
#include "actors/bowser_flame/bowser_flame_ci.inc.c"

// 0x0601C000
static const Vtx flame_seg6_vertex_0601C000[] = {
#include "assets/rom/generated/e506c14a25d5abdf1896.inc.c"







};

// 0x0601C080 - 0x0601C0B0
const Gfx flame_seg6_dl_0601C080[] = {
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_MODULATERGBA, G_CC_MODULATERGBA),
    gsSPGeometryMode(G_LIGHTING, G_SHADING_SMOOTH),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON),
    gsSPEndDisplayList(),
};

// 0x0601C0B0 - 0x0601C0C8
const Gfx flame_seg6_dl_0601C0B0[] = {
    gsSP2Triangles( 0,  1,  2, 0x0,  0,  2,  3, 0x0),
    gsSPEndDisplayList(),
};

// 0x0601C0C8 - 0x0601C0E0
const Gfx flame_seg6_dl_0601C0C8[] = {
    gsSP2Triangles( 4,  5,  6, 0x0,  4,  6,  7, 0x0),
    gsSPEndDisplayList(),
};

// 0x0601C0E0 - 0x0601C108
const Gfx flame_seg6_dl_0601C0E0[] = {
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_OFF),
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsSPSetGeometryMode(G_LIGHTING),
    gsSPEndDisplayList(),
};

// 0x0601C108 - 0x0601C1A8
const Gfx flame_seg6_dl_0601C108[] = {
    gsSPDisplayList(flame_seg6_dl_0601C080),
    FLAME_LOAD_TEXTURE_00_0,
    gsSPVertex(flame_seg6_vertex_0601C000, 8, 0),
    gsSPDisplayList(flame_seg6_dl_0601C0B0),
    FLAME_LOAD_TEXTURE_00_1,
    gsSPDisplayList(flame_seg6_dl_0601C0C8),
    gsDPPipeSync(),
    gsDPSetTextureLUT(G_TT_NONE),
    gsSPDisplayList(flame_seg6_dl_0601C0E0),
    gsSPEndDisplayList(),
};

// 0x0601C1A8 - 0x0601C248
const Gfx flame_seg6_dl_0601C1A8[] = {
    gsSPDisplayList(flame_seg6_dl_0601C080),
    FLAME_LOAD_TEXTURE_01_0,
    gsSPVertex(flame_seg6_vertex_0601C000, 8, 0),
    gsSPDisplayList(flame_seg6_dl_0601C0B0),
    FLAME_LOAD_TEXTURE_01_1,
    gsSPDisplayList(flame_seg6_dl_0601C0C8),
    gsDPPipeSync(),
    gsDPSetTextureLUT(G_TT_NONE),
    gsSPDisplayList(flame_seg6_dl_0601C0E0),
    gsSPEndDisplayList(),
};

// 0x0601C248 - 0x0601C2E8
const Gfx flame_seg6_dl_0601C248[] = {
    gsSPDisplayList(flame_seg6_dl_0601C080),
    FLAME_LOAD_TEXTURE_02_0,
    gsSPVertex(flame_seg6_vertex_0601C000, 8, 0),
    gsSPDisplayList(flame_seg6_dl_0601C0B0),
    FLAME_LOAD_TEXTURE_02_1,
    gsSPDisplayList(flame_seg6_dl_0601C0C8),
    gsDPPipeSync(),
    gsDPSetTextureLUT(G_TT_NONE),
    gsSPDisplayList(flame_seg6_dl_0601C0E0),
    gsSPEndDisplayList(),
};

// 0x0601C2E8 - 0x0601C388
const Gfx flame_seg6_dl_0601C2E8[] = {
    gsSPDisplayList(flame_seg6_dl_0601C080),
    FLAME_LOAD_TEXTURE_03_0,
    gsSPVertex(flame_seg6_vertex_0601C000, 8, 0),
    gsSPDisplayList(flame_seg6_dl_0601C0B0),
    FLAME_LOAD_TEXTURE_03_1,
    gsSPDisplayList(flame_seg6_dl_0601C0C8),
    gsDPPipeSync(),
    gsDPSetTextureLUT(G_TT_NONE),
    gsSPDisplayList(flame_seg6_dl_0601C0E0),
    gsSPEndDisplayList(),
};

// 0x0601C388 - 0x0601C428
const Gfx flame_seg6_dl_0601C388[] = {
    gsSPDisplayList(flame_seg6_dl_0601C080),
    FLAME_LOAD_TEXTURE_04_0,
    gsSPVertex(flame_seg6_vertex_0601C000, 8, 0),
    gsSPDisplayList(flame_seg6_dl_0601C0B0),
    FLAME_LOAD_TEXTURE_04_1,
    gsSPDisplayList(flame_seg6_dl_0601C0C8),
    gsDPPipeSync(),
    gsDPSetTextureLUT(G_TT_NONE),
    gsSPDisplayList(flame_seg6_dl_0601C0E0),
    gsSPEndDisplayList(),
};

// 0x0601C428 - 0x0601C4C8
const Gfx flame_seg6_dl_0601C428[] = {
    gsSPDisplayList(flame_seg6_dl_0601C080),
    FLAME_LOAD_TEXTURE_05_0,
    gsSPVertex(flame_seg6_vertex_0601C000, 8, 0),
    gsSPDisplayList(flame_seg6_dl_0601C0B0),
    FLAME_LOAD_TEXTURE_05_1,
    gsSPDisplayList(flame_seg6_dl_0601C0C8),
    gsDPPipeSync(),
    gsDPSetTextureLUT(G_TT_NONE),
    gsSPDisplayList(flame_seg6_dl_0601C0E0),
    gsSPEndDisplayList(),
};

// 0x0601C4C8 - 0x0601C568
const Gfx flame_seg6_dl_0601C4C8[] = {
    gsSPDisplayList(flame_seg6_dl_0601C080),
    FLAME_LOAD_TEXTURE_06_0,
    gsSPVertex(flame_seg6_vertex_0601C000, 8, 0),
    gsSPDisplayList(flame_seg6_dl_0601C0B0),
    FLAME_LOAD_TEXTURE_06_1,
    gsSPDisplayList(flame_seg6_dl_0601C0C8),
    gsDPPipeSync(),
    gsDPSetTextureLUT(G_TT_NONE),
    gsSPDisplayList(flame_seg6_dl_0601C0E0),
    gsSPEndDisplayList(),
};

// 0x0601C568 - 0x0601C608
const Gfx flame_seg6_dl_0601C568[] = {
    gsSPDisplayList(flame_seg6_dl_0601C080),
    FLAME_LOAD_TEXTURE_07_0,
    gsSPVertex(flame_seg6_vertex_0601C000, 8, 0),
    gsSPDisplayList(flame_seg6_dl_0601C0B0),
    FLAME_LOAD_TEXTURE_07_1,
    gsSPDisplayList(flame_seg6_dl_0601C0C8),
    gsDPPipeSync(),
    gsDPSetTextureLUT(G_TT_NONE),
    gsSPDisplayList(flame_seg6_dl_0601C0E0),
    gsSPEndDisplayList(),
};

// 0x0601C608 - 0x0601C6A8
const Gfx flame_seg6_dl_0601C608[] = {
    gsSPDisplayList(flame_seg6_dl_0601C080),
    FLAME_LOAD_TEXTURE_08_0,
    gsSPVertex(flame_seg6_vertex_0601C000, 8, 0),
    gsSPDisplayList(flame_seg6_dl_0601C0B0),
    FLAME_LOAD_TEXTURE_08_1,
    gsSPDisplayList(flame_seg6_dl_0601C0C8),
    gsDPPipeSync(),
    gsDPSetTextureLUT(G_TT_NONE),
    gsSPDisplayList(flame_seg6_dl_0601C0E0),
    gsSPEndDisplayList(),
};

// 0x0601C6A8 - 0x0601C748
const Gfx flame_seg6_dl_0601C6A8[] = {
    gsSPDisplayList(flame_seg6_dl_0601C080),
    FLAME_LOAD_TEXTURE_09_0,
    gsSPVertex(flame_seg6_vertex_0601C000, 8, 0),
    gsSPDisplayList(flame_seg6_dl_0601C0B0),
    FLAME_LOAD_TEXTURE_09_1,
    gsSPDisplayList(flame_seg6_dl_0601C0C8),
    gsDPPipeSync(),
    gsDPSetTextureLUT(G_TT_NONE),
    gsSPDisplayList(flame_seg6_dl_0601C0E0),
    gsSPEndDisplayList(),
};

// 0x0601C748 - 0x0601C7E8
const Gfx flame_seg6_dl_0601C748[] = {
    gsSPDisplayList(flame_seg6_dl_0601C080),
    FLAME_LOAD_TEXTURE_10_0,
    gsSPVertex(flame_seg6_vertex_0601C000, 8, 0),
    gsSPDisplayList(flame_seg6_dl_0601C0B0),
    FLAME_LOAD_TEXTURE_10_1,
    gsSPDisplayList(flame_seg6_dl_0601C0C8),
    gsDPPipeSync(),
    gsDPSetTextureLUT(G_TT_NONE),
    gsSPDisplayList(flame_seg6_dl_0601C0E0),
    gsSPEndDisplayList(),
};

// 0x0601C7E8 - 0x0601C888
const Gfx flame_seg6_dl_0601C7E8[] = {
    gsSPDisplayList(flame_seg6_dl_0601C080),
    FLAME_LOAD_TEXTURE_11_0,
    gsSPVertex(flame_seg6_vertex_0601C000, 8, 0),
    gsSPDisplayList(flame_seg6_dl_0601C0B0),
    FLAME_LOAD_TEXTURE_11_1,
    gsSPDisplayList(flame_seg6_dl_0601C0C8),
    gsDPPipeSync(),
    gsDPSetTextureLUT(G_TT_NONE),
    gsSPDisplayList(flame_seg6_dl_0601C0E0),
    gsSPEndDisplayList(),
};

// 0x0601C888 - 0x0601C928
const Gfx flame_seg6_dl_0601C888[] = {
    gsSPDisplayList(flame_seg6_dl_0601C080),
    FLAME_LOAD_TEXTURE_12_0,
    gsSPVertex(flame_seg6_vertex_0601C000, 8, 0),
    gsSPDisplayList(flame_seg6_dl_0601C0B0),
    FLAME_LOAD_TEXTURE_12_1,
    gsSPDisplayList(flame_seg6_dl_0601C0C8),
    gsDPPipeSync(),
    gsDPSetTextureLUT(G_TT_NONE),
    gsSPDisplayList(flame_seg6_dl_0601C0E0),
    gsSPEndDisplayList(),
};

// 0x0601C928 - 0x0601C9C8
const Gfx flame_seg6_dl_0601C928[] = {
    gsSPDisplayList(flame_seg6_dl_0601C080),
    FLAME_LOAD_TEXTURE_13_0,
    gsSPVertex(flame_seg6_vertex_0601C000, 8, 0),
    gsSPDisplayList(flame_seg6_dl_0601C0B0),
    FLAME_LOAD_TEXTURE_13_1,
    gsSPDisplayList(flame_seg6_dl_0601C0C8),
    gsDPPipeSync(),
    gsDPSetTextureLUT(G_TT_NONE),
    gsSPDisplayList(flame_seg6_dl_0601C0E0),
    gsSPEndDisplayList(),
};
