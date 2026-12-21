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

#define AREA_TEXTURE_BANK 3
#include "levels/castle_inside/texture.inc.c"
#undef AREA_TEXTURE_BANK

#include "levels/castle_inside/areas/3/collision.inc.c"
#include "levels/castle_inside/areas/3/room.inc.c"

#include "levels/castle_inside/areas/3/1/model.inc.c"
#include "levels/castle_inside/areas/3/2/model.inc.c"
#include "levels/castle_inside/areas/3/3/model.inc.c"
#include "levels/castle_inside/areas/3/4/model.inc.c"
#include "levels/castle_inside/areas/3/5/model.inc.c"
#include "levels/castle_inside/areas/3/6/model.inc.c"
#include "levels/castle_inside/areas/3/7/model.inc.c"
#include "levels/castle_inside/areas/3/8/model.inc.c"
#include "levels/castle_inside/areas/3/9/model.inc.c"
#include "levels/castle_inside/areas/3/10/model.inc.c"
#include "levels/castle_inside/areas/3/11/model.inc.c"

struct CastleAreaBankHeader castle_inside_area_bank_header CASTLE_AREA_BANK_HEADER_ATTR = {
    CASTLE_AREA_BANK_MAGIC,
    CASTLE_AREA_BANK_LOAD_COURSE_TEXTURES | CASTLE_AREA_BANK_HAS_TERRAIN,
    inside_castle_seg7_area_3_collision,
    inside_castle_seg7_area_3_rooms,
};
