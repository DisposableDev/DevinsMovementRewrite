// Flame

// 0x030172E0
static const Vtx flame_seg3_vertex_030172E0[] = {
#include "assets/rom/generated/d3e3d04e2cc27f6a0377.inc.c"



};

// 0x03017320
ALIGNED8 static const Texture flame_seg3_texture_03017320[] = {
#include "actors/flame/flame_0.ia16.inc.c"
};

// 0x03017B20
ALIGNED8 static const Texture flame_seg3_texture_03017B20[] = {
#include "actors/flame/flame_1.ia16.inc.c"
};

// 0x03018320
ALIGNED8 static const Texture flame_seg3_texture_03018320[] = {
#include "actors/flame/flame_2.ia16.inc.c"
};

// 0x03018B20
ALIGNED8 static const Texture flame_seg3_texture_03018B20[] = {
#include "actors/flame/flame_3.ia16.inc.c"
};

// 0x03019320
ALIGNED8 static const Texture flame_seg3_texture_03019320[] = {
#include "actors/flame/flame_4.ia16.inc.c"
};

// 0x03019B20
ALIGNED8 static const Texture flame_seg3_texture_03019B20[] = {
#include "actors/flame/flame_5.ia16.inc.c"
};

// 0x0301A320
ALIGNED8 static const Texture flame_seg3_texture_0301A320[] = {
#include "actors/flame/flame_6.ia16.inc.c"
};

// 0x0301AB20
ALIGNED8 static const Texture flame_seg3_texture_0301AB20[] = {
#include "actors/flame/flame_7.ia16.inc.c"
};

// 0x0301B320 - 0x0301B3B0
const Gfx flame_seg3_dl_0301B320[] = {
    gsSPClearGeometryMode(G_LIGHTING | G_SHADING_SMOOTH),
    gsDPSetEnvColor(255, 50, 0, 200),
    gsDPSetCombineMode(G_CC_FADEA, G_CC_FADEA),
    gsDPSetTile(G_IM_FMT_IA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_CLAMP, 5, G_TX_NOLOD, G_TX_CLAMP, 5, G_TX_NOLOD),
    gsDPLoadSync(),
    gsDPLoadBlock(G_TX_LOADTILE, 0, 0, 32 * 32 - 1, CALC_DXT(32, G_IM_SIZ_16b_BYTES)),
    gsDPSetTile(G_IM_FMT_IA, G_IM_SIZ_16b, 8, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 5, G_TX_NOLOD, G_TX_CLAMP, 5, G_TX_NOLOD),
    gsDPSetTileSize(0, 0, 0, (32 - 1) << G_TEXTURE_IMAGE_FRAC, (32 - 1) << G_TEXTURE_IMAGE_FRAC),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON),
    gsSPVertex(flame_seg3_vertex_030172E0, 4, 0),
    gsSP1Quadrangle(0, 1, 2, 3, 0x0),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_OFF),
    gsDPPipeSync(),
    gsSPSetGeometryMode(G_LIGHTING | G_SHADING_SMOOTH),
    gsDPSetEnvColor(255, 255, 255, 255),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsSPEndDisplayList(),
};

// 0x0301B3B0 - 0x0301B3C8
const Gfx flame_seg3_dl_0301B3B0[] = {
    gsDPPipeSync(),
    gsDPSetTextureImage(G_IM_FMT_IA, G_IM_SIZ_16b, 1, flame_seg3_texture_03017320),
    gsSPBranchList(flame_seg3_dl_0301B320),
};

// 0x0301B3C8 - 0x0301B3E0
const Gfx flame_seg3_dl_0301B3C8[] = {
    gsDPPipeSync(),
    gsDPSetTextureImage(G_IM_FMT_IA, G_IM_SIZ_16b, 1, flame_seg3_texture_03017B20),
    gsSPBranchList(flame_seg3_dl_0301B320),
};

// 0x0301B3E0 - 0x0301B3F8
const Gfx flame_seg3_dl_0301B3E0[] = {
    gsDPPipeSync(),
    gsDPSetTextureImage(G_IM_FMT_IA, G_IM_SIZ_16b, 1, flame_seg3_texture_03018320),
    gsSPBranchList(flame_seg3_dl_0301B320),
};

// 0x0301B3F8 - 0x0301B410
const Gfx flame_seg3_dl_0301B3F8[] = {
    gsDPPipeSync(),
    gsDPSetTextureImage(G_IM_FMT_IA, G_IM_SIZ_16b, 1, flame_seg3_texture_03018B20),
    gsSPBranchList(flame_seg3_dl_0301B320),
};

// 0x0301B410 - 0x0301B428
const Gfx flame_seg3_dl_0301B410[] = {
    gsDPPipeSync(),
    gsDPSetTextureImage(G_IM_FMT_IA, G_IM_SIZ_16b, 1, flame_seg3_texture_03019320),
    gsSPBranchList(flame_seg3_dl_0301B320),
};

// 0x0301B428 - 0x0301B440
const Gfx flame_seg3_dl_0301B428[] = {
    gsDPPipeSync(),
    gsDPSetTextureImage(G_IM_FMT_IA, G_IM_SIZ_16b, 1, flame_seg3_texture_03019B20),
    gsSPBranchList(flame_seg3_dl_0301B320),
};

// 0x0301B440 - 0x0301B458
const Gfx flame_seg3_dl_0301B440[] = {
    gsDPPipeSync(),
    gsDPSetTextureImage(G_IM_FMT_IA, G_IM_SIZ_16b, 1, flame_seg3_texture_0301A320),
    gsSPBranchList(flame_seg3_dl_0301B320),
};

// 0x0301B458 - 0x0301B470
const Gfx flame_seg3_dl_0301B458[] = {
    gsDPPipeSync(),
    gsDPSetTextureImage(G_IM_FMT_IA, G_IM_SIZ_16b, 1, flame_seg3_texture_0301AB20),
    gsSPBranchList(flame_seg3_dl_0301B320),
};

// 0x0301B470 - 0x0301B500
const Gfx flame_seg3_dl_0301B470[] = {
    gsSPClearGeometryMode(G_LIGHTING | G_SHADING_SMOOTH),
    gsDPSetEnvColor(100, 100, 255, 255),
    gsDPSetCombineMode(G_CC_FADEA, G_CC_FADEA),
    gsDPSetTile(G_IM_FMT_IA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_CLAMP, 5, G_TX_NOLOD, G_TX_CLAMP, 5, G_TX_NOLOD),
    gsDPLoadSync(),
    gsDPLoadBlock(G_TX_LOADTILE, 0, 0, 32 * 32 - 1, CALC_DXT(32, G_IM_SIZ_16b_BYTES)),
    gsDPSetTile(G_IM_FMT_IA, G_IM_SIZ_16b, 8, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 5, G_TX_NOLOD, G_TX_CLAMP, 5, G_TX_NOLOD),
    gsDPSetTileSize(0, 0, 0, (32 - 1) << G_TEXTURE_IMAGE_FRAC, (32 - 1) << G_TEXTURE_IMAGE_FRAC),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON),
    gsSPVertex(flame_seg3_vertex_030172E0, 4, 0),
    gsSP1Quadrangle(0, 1, 2, 3, 0x0),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_OFF),
    gsDPPipeSync(),
    gsSPSetGeometryMode(G_LIGHTING | G_SHADING_SMOOTH),
    gsDPSetEnvColor(255, 255, 255, 255),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsSPEndDisplayList(),
};

// 0x0301B500 - 0x0301B518
const Gfx flame_seg3_dl_0301B500[] = {
    gsDPPipeSync(),
    gsDPSetTextureImage(G_IM_FMT_IA, G_IM_SIZ_16b, 1, flame_seg3_texture_03017320),
    gsSPBranchList(flame_seg3_dl_0301B470),
};

// 0x0301B518 - 0x0301B530
const Gfx flame_seg3_dl_0301B518[] = {
    gsDPPipeSync(),
    gsDPSetTextureImage(G_IM_FMT_IA, G_IM_SIZ_16b, 1, flame_seg3_texture_03017B20),
    gsSPBranchList(flame_seg3_dl_0301B470),
};

// 0x0301B530 - 0x0301B548
const Gfx flame_seg3_dl_0301B530[] = {
    gsDPPipeSync(),
    gsDPSetTextureImage(G_IM_FMT_IA, G_IM_SIZ_16b, 1, flame_seg3_texture_03018320),
    gsSPBranchList(flame_seg3_dl_0301B470),
};

// 0x0301B548 - 0x0301B560
const Gfx flame_seg3_dl_0301B548[] = {
    gsDPPipeSync(),
    gsDPSetTextureImage(G_IM_FMT_IA, G_IM_SIZ_16b, 1, flame_seg3_texture_03018B20),
    gsSPBranchList(flame_seg3_dl_0301B470),
};

// 0x0301B560 - 0x0301B578
const Gfx flame_seg3_dl_0301B560[] = {
    gsDPPipeSync(),
    gsDPSetTextureImage(G_IM_FMT_IA, G_IM_SIZ_16b, 1, flame_seg3_texture_03019320),
    gsSPBranchList(flame_seg3_dl_0301B470),
};

// 0x0301B578 - 0x0301B590
const Gfx flame_seg3_dl_0301B578[] = {
    gsDPPipeSync(),
    gsDPSetTextureImage(G_IM_FMT_IA, G_IM_SIZ_16b, 1, flame_seg3_texture_03019B20),
    gsSPBranchList(flame_seg3_dl_0301B470),
};

// 0x0301B590 - 0x0301B5A8
const Gfx flame_seg3_dl_0301B590[] = {
    gsDPPipeSync(),
    gsDPSetTextureImage(G_IM_FMT_IA, G_IM_SIZ_16b, 1, flame_seg3_texture_0301A320),
    gsSPBranchList(flame_seg3_dl_0301B470),
};

// 0x0301B5A8 - 0x0301B5C0
const Gfx flame_seg3_dl_0301B5A8[] = {
    gsDPPipeSync(),
    gsDPSetTextureImage(G_IM_FMT_IA, G_IM_SIZ_16b, 1, flame_seg3_texture_0301AB20),
    gsSPBranchList(flame_seg3_dl_0301B470),
};

const Gfx flame_red_reuse_dl[] = {
    gsSPClearGeometryMode(G_LIGHTING | G_SHADING_SMOOTH),
    gsDPSetEnvColor(255, 50, 0, 200),
    gsDPSetCombineMode(G_CC_FADEA, G_CC_FADEA),
    gsDPSetTile(G_IM_FMT_IA, G_IM_SIZ_16b, 8, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 5, G_TX_NOLOD, G_TX_CLAMP, 5, G_TX_NOLOD),
    gsDPSetTileSize(0, 0, 0, (32 - 1) << G_TEXTURE_IMAGE_FRAC, (32 - 1) << G_TEXTURE_IMAGE_FRAC),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON),
    gsSPVertex(flame_seg3_vertex_030172E0, 4, 0),
    gsSP1Quadrangle(0, 1, 2, 3, 0x0),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_OFF),
    gsDPPipeSync(),
    gsSPSetGeometryMode(G_LIGHTING | G_SHADING_SMOOTH),
    gsDPSetEnvColor(255, 255, 255, 255),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsSPEndDisplayList(),
};

const Gfx flame_blue_reuse_dl[] = {
    gsSPClearGeometryMode(G_LIGHTING | G_SHADING_SMOOTH),
    gsDPSetEnvColor(100, 100, 255, 255),
    gsDPSetCombineMode(G_CC_FADEA, G_CC_FADEA),
    gsDPSetTile(G_IM_FMT_IA, G_IM_SIZ_16b, 8, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 5, G_TX_NOLOD, G_TX_CLAMP, 5, G_TX_NOLOD),
    gsDPSetTileSize(0, 0, 0, (32 - 1) << G_TEXTURE_IMAGE_FRAC, (32 - 1) << G_TEXTURE_IMAGE_FRAC),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON),
    gsSPVertex(flame_seg3_vertex_030172E0, 4, 0),
    gsSP1Quadrangle(0, 1, 2, 3, 0x0),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_OFF),
    gsDPPipeSync(),
    gsSPSetGeometryMode(G_LIGHTING | G_SHADING_SMOOTH),
    gsDPSetEnvColor(255, 255, 255, 255),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsSPEndDisplayList(),
};

#include "actors/flame/bowser_flame_lod.h"
#include "actors/flame/bowser_flame_lod_data.inc.c"

#define BOWSER_FLAME_LOAD(name, texture, width, height, maskS, maskT) \
    static const Gfx name[] = { \
        gsDPPipeSync(), \
        gsDPLoadTextureBlock(texture, G_IM_FMT_IA, G_IM_SIZ_16b, width, height, 0, \
                            G_TX_CLAMP, G_TX_CLAMP, maskS, maskT, G_TX_NOLOD, G_TX_NOLOD), \
        gsSPEndDisplayList(), \
    }

BOWSER_FLAME_LOAD(sBowserFlameAtlasLoad, sBowserFlameAtlas, 64, 32, 6, 5);
BOWSER_FLAME_LOAD(sBowserFlameLoad0, flame_seg3_texture_03017320, 32, 32, 5, 5);
BOWSER_FLAME_LOAD(sBowserFlameLoad1, flame_seg3_texture_03017B20, 32, 32, 5, 5);
BOWSER_FLAME_LOAD(sBowserFlameLoad2, flame_seg3_texture_03018320, 32, 32, 5, 5);
BOWSER_FLAME_LOAD(sBowserFlameLoad3, flame_seg3_texture_03018B20, 32, 32, 5, 5);
BOWSER_FLAME_LOAD(sBowserFlameLoad4, flame_seg3_texture_03019320, 32, 32, 5, 5);
BOWSER_FLAME_LOAD(sBowserFlameLoad5, flame_seg3_texture_03019B20, 32, 32, 5, 5);
BOWSER_FLAME_LOAD(sBowserFlameLoad6, flame_seg3_texture_0301A320, 32, 32, 5, 5);
BOWSER_FLAME_LOAD(sBowserFlameLoad7, flame_seg3_texture_0301AB20, 32, 32, 5, 5);

#define BOWSER_FLAME_LOD_MATERIAL(name, load, vertices, r, g, b, a) \
    static const Gfx name##Draw[] = { \
        gsSPClearGeometryMode(G_LIGHTING | G_SHADING_SMOOTH), \
        gsDPSetEnvColor(r, g, b, a), \
        gsDPSetCombineMode(G_CC_FADEA, G_CC_FADEA), \
        gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON), \
        gsSPVertex(vertices, 4, 0), \
        gsSP1Quadrangle(0, 1, 2, 3, 0), \
        gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_OFF), \
        gsDPPipeSync(), \
        gsSPSetGeometryMode(G_LIGHTING | G_SHADING_SMOOTH), \
        gsDPSetEnvColor(255, 255, 255, 255), \
        gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE), \
        gsSPEndDisplayList(), \
    }; \
    static const Gfx name##Full[] = { gsSPDisplayList(load), gsSPBranchList(name##Draw) }

#define BOWSER_FLAME_FRAMES(apply, name) \
    apply(name, 0), apply(name, 1), apply(name, 2), apply(name, 3), \
    apply(name, 4), apply(name, 5), apply(name, 6), apply(name, 7)

#define BOWSER_FLAME_DEFINE(color, red, green, blue, alpha, frame) \
    BOWSER_FLAME_LOD_MATERIAL(sBowserFlameCropped##color##frame, sBowserFlameLoad##frame, \
                             sBowserFlameCroppedVertices[frame], red, green, blue, alpha); \
    BOWSER_FLAME_LOD_MATERIAL(sBowserFlameAtlas##color##frame, sBowserFlameAtlasLoad, \
                             sBowserFlameAtlasVertices[frame], red, green, blue, alpha)

#define BOWSER_FLAME_DEFINE_PAIR(frame) \
    BOWSER_FLAME_DEFINE(Red, 255, 50, 0, 200, frame); \
    BOWSER_FLAME_DEFINE(Blue, 100, 100, 255, 255, frame)

BOWSER_FLAME_DEFINE_PAIR(0);
BOWSER_FLAME_DEFINE_PAIR(1);
BOWSER_FLAME_DEFINE_PAIR(2);
BOWSER_FLAME_DEFINE_PAIR(3);
BOWSER_FLAME_DEFINE_PAIR(4);
BOWSER_FLAME_DEFINE_PAIR(5);
BOWSER_FLAME_DEFINE_PAIR(6);
BOWSER_FLAME_DEFINE_PAIR(7);

#define BOWSER_FLAME_MATERIAL(name, load) { name##Full, name##Draw, load }
#define BOWSER_FLAME_CROP_ENTRY(color, frame) \
    BOWSER_FLAME_MATERIAL(sBowserFlameCropped##color##frame, sBowserFlameLoad##frame)
#define BOWSER_FLAME_ATLAS_ENTRY(color, frame) \
    BOWSER_FLAME_MATERIAL(sBowserFlameAtlas##color##frame, sBowserFlameAtlasLoad)

const struct BowserFlameMaterial
    gBowserFlameMaterials[BOWSER_FLAME_LOD_COUNT][2][BOWSER_FLAME_FRAME_COUNT] = {
        [BOWSER_FLAME_CROPPED] = {
            { BOWSER_FLAME_FRAMES(BOWSER_FLAME_CROP_ENTRY, Red) },
            { BOWSER_FLAME_FRAMES(BOWSER_FLAME_CROP_ENTRY, Blue) },
        },
        [BOWSER_FLAME_ATLAS] = {
            { BOWSER_FLAME_FRAMES(BOWSER_FLAME_ATLAS_ENTRY, Red) },
            { BOWSER_FLAME_FRAMES(BOWSER_FLAME_ATLAS_ENTRY, Blue) },
        },
    };

#undef BOWSER_FLAME_ATLAS_ENTRY
#undef BOWSER_FLAME_CROP_ENTRY
#undef BOWSER_FLAME_MATERIAL
#undef BOWSER_FLAME_DEFINE_PAIR
#undef BOWSER_FLAME_DEFINE
#undef BOWSER_FLAME_FRAMES
#undef BOWSER_FLAME_LOD_MATERIAL
#undef BOWSER_FLAME_LOAD
