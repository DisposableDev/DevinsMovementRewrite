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

#include "levels/castle_inside/texture.inc.c"
#include "levels/castle_inside/painting.inc.c"
// The finale also uses the main-floor rug display list.
#include "levels/castle_inside/areas/1/6/model.inc.c"
#include "levels/castle_inside/trap_door/model.inc.c"
#include "levels/castle_inside/star_door/model.inc.c"
#include "levels/castle_inside/clock_minute_hand/model.inc.c"
#include "levels/castle_inside/clock_hour_hand/model.inc.c"
#include "levels/castle_inside/water_level_pillar/model.inc.c"

#include "levels/castle_inside/areas/1/macro.inc.c"
#include "levels/castle_inside/areas/2/macro.inc.c"
#include "levels/castle_inside/areas/3/macro.inc.c"
#include "levels/castle_inside/trap_door/collision.inc.c"
#include "levels/castle_inside/star_door/collision.inc.c"
#include "levels/castle_inside/water_level_pillar/collision.inc.c"
#include "levels/castle_inside/areas/3/trajectory.inc.c"
#include "levels/castle_inside/areas/3/movtext.inc.c"
#include "levels/castle_inside/areas/4/collision.inc.c"

// Invisible floor and inward-facing walls. No death plane or exit warps.
const Collision castle_mirror_void_collision[] = {
    COL_INIT(),
    COL_VERTEX_INIT(8),
    COL_VERTEX(-6000, 0, -6000),
    COL_VERTEX(-6000, 0, 6000),
    COL_VERTEX(6000, 0, 6000),
    COL_VERTEX(6000, 0, -6000),
    COL_VERTEX(-6000, 4000, -6000),
    COL_VERTEX(-6000, 4000, 6000),
    COL_VERTEX(6000, 4000, 6000),
    COL_VERTEX(6000, 4000, -6000),
    COL_TRI_INIT(SURFACE_DEFAULT, 10),
    COL_TRI(0, 1, 2),
    COL_TRI(0, 2, 3),
    COL_TRI(0, 4, 5),
    COL_TRI(0, 5, 1),
    COL_TRI(1, 5, 6),
    COL_TRI(1, 6, 2),
    COL_TRI(2, 6, 7),
    COL_TRI(2, 7, 3),
    COL_TRI(3, 7, 4),
    COL_TRI(3, 4, 0),
    COL_TRI_STOP(),
    COL_END(),
};
