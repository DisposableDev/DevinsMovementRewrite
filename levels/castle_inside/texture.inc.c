// Each compiled bank carries the textures it uses.
#ifndef AREA_TEXTURE_BANK
ALIGNED8 const Texture texture_castle_light[] = {
#include "levels/castle_inside/castle_light.ia16.inc.c"
};

// 0x07000800 - 0x07001000
ALIGNED8 const Texture inside_castle_seg7_texture_07000800[] = {
#include "levels/castle_inside/1.rgba16.lossless_ci8.inc.c"
};

ALIGNED8 const Texture inside_castle_seg7_texture_07000800_tlut[] = {
#include "levels/castle_inside/1.rgba16.lossless_ci8.pal"
};

// 0x07003000 - 0x07003800
ALIGNED8 const Texture inside_castle_seg7_texture_07003000[] = {
#include "levels/castle_inside/4.rgba16.inc.c"
};

// 0x07003800 - 0x07004800
ALIGNED8 const Texture inside_castle_seg7_texture_07003800[] = {
#include "levels/castle_inside/5.rgba16.inc.c"
};

// 0x07004800 - 0x07005800
ALIGNED8 const Texture inside_castle_seg7_texture_07004800[] = {
#include "levels/castle_inside/6.rgba16.inc.c"
};

// 0x07005800 - 0x07006000
ALIGNED8 const Texture inside_castle_seg7_texture_07005800[] = {
#include "levels/castle_inside/7.rgba16.lossless_ci8.inc.c"
};

ALIGNED8 const Texture inside_castle_seg7_texture_07005800_tlut[] = {
#include "levels/castle_inside/7.rgba16.lossless_ci8.pal"
};

// 0x07006000 - 0x07006800
ALIGNED8 const Texture inside_castle_seg7_texture_peach_top_left[] = {
#include "levels/castle_inside/8.rgba16.inc.c"
};

// 0x07006800 - 0x07007000
ALIGNED8 const Texture inside_castle_seg7_texture_peach_top_right[] = {
#include "levels/castle_inside/9.rgba16.inc.c"
};

// 0x07007000 - 0x07007800
ALIGNED8 const Texture inside_castle_seg7_texture_peach_bottom_left[] = {
#include "levels/castle_inside/10.rgba16.inc.c"
};

// 0x07007800 - 0x07008000
ALIGNED8 const Texture inside_castle_seg7_texture_peach_bottom_right[] = {
#include "levels/castle_inside/11.rgba16.inc.c"
};

// 0x07008000 - 0x07008800
ALIGNED8 const Texture inside_castle_seg7_texture_bowser_top_left[] = {
#include "levels/castle_inside/12.rgba16.inc.c"
};

// 0x07008800 - 0x07009000
ALIGNED8 const Texture inside_castle_seg7_texture_bowser_top_right[] = {
#include "levels/castle_inside/13.rgba16.inc.c"
};

// 0x07009000 - 0x07009800
ALIGNED8 const Texture inside_castle_seg7_texture_bowser_bottom_left[] = {
#include "levels/castle_inside/14.rgba16.inc.c"
};

// 0x07009800 - 0x0700A000
ALIGNED8 const Texture inside_castle_seg7_texture_bowser_bottom_right[] = {
#include "levels/castle_inside/15.rgba16.inc.c"
};

#elif AREA_TEXTURE_BANK == 1
// 0x07002000 - 0x07003000
ALIGNED8 const Texture inside_castle_seg7_texture_07002000[] = {
#include "levels/castle_inside/3.rgba16.inc.c"
};
#elif AREA_TEXTURE_BANK == 2
// 0x0700A000 - 0x0700A800
ALIGNED8 const Texture inside_castle_seg7_texture_light_radial_inverse[] = {
#include "levels/castle_inside/16.ia16.inc.c"
};
#elif AREA_TEXTURE_BANK == 3
// 0x07001000 - 0x07002000
ALIGNED8 const Texture inside_castle_seg7_texture_07001000[] = {
#include "levels/castle_inside/2.ia16.inc.c"
};
#endif
