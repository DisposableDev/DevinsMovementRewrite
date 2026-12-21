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

#define AREA_TEXTURE_BANK 2
#include "levels/castle_inside/texture.inc.c"
#undef AREA_TEXTURE_BANK

#include "levels/castle_inside/areas/2/collision.inc.c"
#include "levels/castle_inside/areas/2/room.inc.c"

#include "levels/castle_inside/areas/2/1/model.inc.c"
#include "levels/castle_inside/areas/2/2/model.inc.c"
#include "levels/castle_inside/areas/2/3/model.inc.c"
#include "levels/castle_inside/areas/2/4/model.inc.c"
#include "levels/castle_inside/areas/2/5/model.inc.c"
#include "levels/castle_inside/areas/2/6/model.inc.c"
#include "levels/castle_inside/areas/2/7/model.inc.c"
#include "levels/castle_inside/areas/2/8/model.inc.c"
#include "levels/castle_inside/areas/2/9/model.inc.c"
#include "levels/castle_inside/areas/2/pendulum/model.inc.c"
#include "levels/castle_inside/areas/2/10/model.inc.c"
#include "levels/castle_inside/areas/2/11/model.inc.c"
#include "levels/castle_inside/areas/2/12/model.inc.c"
#include "levels/castle_inside/areas/2/13/model.inc.c"
#include "levels/castle_inside/areas/2/14/model.inc.c"
#include "levels/castle_inside/areas/2/15/model.inc.c"

struct CastleAreaBankHeader castle_inside_area_bank_header CASTLE_AREA_BANK_HEADER_ATTR = {
    CASTLE_AREA_BANK_MAGIC,
    CASTLE_AREA_BANK_LOAD_COURSE_TEXTURES | CASTLE_AREA_BANK_HAS_TERRAIN,
    inside_castle_seg7_area_2_collision,
    inside_castle_seg7_area_2_rooms,
};
