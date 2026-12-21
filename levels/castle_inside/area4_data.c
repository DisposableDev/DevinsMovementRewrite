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

ALIGNED8 const Texture castle_finale_platform_texture[] = {
#include "textures/inside/inside_castle_textures.04000.rgba16.inc.c"
};

#include "levels/castle_inside/areas/4/guest_models.inc.c"
#include "levels/castle_inside/areas/4/platform.inc.c"
#include "levels/castle_inside/areas/4/pool.inc.c"
#include "levels/castle_inside/areas/4/sunbeam.inc.c"
#include "levels/castle_inside/areas/4/movtext.inc.c"

/* This bank has all area 4 assets but no area terrain or course texture bank. */
struct CastleAreaBankHeader castle_inside_area_bank_header CASTLE_AREA_BANK_HEADER_ATTR = {
    CASTLE_AREA_BANK_MAGIC,
    0,
    NULL,
    NULL,
};
