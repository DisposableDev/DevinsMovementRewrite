#include <ultra64.h>
#include "sm64.h"
#include "surface_terrains.h"
#include "moving_texture_macros.h"
#include "level_misc_macros.h"
#include "macro_preset_names.h"
#include "special_preset_names.h"
#include "textures.h"
#include "dialog_ids.h"

#include "make_const_nonconst.h"
#include "levels/castle_inside/shared_textures.h"
#include "levels/castle_inside/area_bank.h"
#include "levels/castle_inside/header.h"

#define AREA_TEXTURE_BANK 1
#include "levels/castle_inside/texture.inc.c"
#undef AREA_TEXTURE_BANK

#include "levels/castle_inside/areas/1/collision.inc.c"
#include "levels/castle_inside/areas/1/room.inc.c"

#include "levels/castle_inside/areas/1/1/model.inc.c"
#include "levels/castle_inside/areas/1/2/model.inc.c"
#include "levels/castle_inside/areas/1/3/model.inc.c"
#include "levels/castle_inside/areas/1/4/model.inc.c"
#include "levels/castle_inside/areas/1/5/model.inc.c"
#include "levels/castle_inside/areas/1/7/model.inc.c"
#include "levels/castle_inside/areas/1/8/model.inc.c"
#include "levels/castle_inside/areas/1/9/model.inc.c"
#include "levels/castle_inside/areas/1/10/model.inc.c"
#include "levels/castle_inside/areas/1/11/model.inc.c"
#include "levels/castle_inside/areas/1/12/model.inc.c"
#include "levels/castle_inside/areas/1/13/model.inc.c"
#include "levels/castle_inside/areas/1/14/model.inc.c"
#include "levels/castle_inside/areas/1/15/model.inc.c"
#include "levels/castle_inside/areas/1/16/model.inc.c"
#include "levels/castle_inside/areas/1/17/model.inc.c"
#include "levels/castle_inside/areas/1/18/model.inc.c"
#include "levels/castle_inside/areas/1/19/model.inc.c"
#include "levels/castle_inside/areas/1/20/model.inc.c"
#include "levels/castle_inside/areas/1/21/model.inc.c"
#include "levels/castle_inside/areas/1/22/model.inc.c"
#include "levels/castle_inside/areas/1/23/model.inc.c"
#include "levels/castle_inside/areas/1/24/model.inc.c"
#include "levels/castle_inside/areas/1/25/model.inc.c"
#include "levels/castle_inside/areas/1/26/model.inc.c"

struct CastleAreaBankHeader castle_inside_area_bank_header CASTLE_AREA_BANK_HEADER_ATTR = {
    CASTLE_AREA_BANK_MAGIC,
    CASTLE_AREA_BANK_LOAD_COURSE_TEXTURES | CASTLE_AREA_BANK_HAS_TERRAIN,
    inside_castle_seg7_area_1_collision,
    inside_castle_seg7_area_1_rooms,
};
