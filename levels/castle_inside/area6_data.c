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

#include "levels/castle_inside/areas/6/model.inc.c"
#include "levels/castle_inside/areas/6/collision.inc.c"

struct CastleAreaBankHeader castle_inside_area_bank_header CASTLE_AREA_BANK_HEADER_ATTR = {
    CASTLE_AREA_BANK_MAGIC,
    CASTLE_AREA_BANK_LOAD_COURSE_TEXTURES | CASTLE_AREA_BANK_HAS_TERRAIN,
    castle_fake_lobby_collision,
    NULL,
};
