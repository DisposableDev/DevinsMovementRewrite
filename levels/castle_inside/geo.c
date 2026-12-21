#include <ultra64.h>
#include "sm64.h"
#include "geo_commands.h"

#include "actors/group15.h"
#include "game/level_geo.h"
#include "game/castle_lobby_finale.h"
#include "game/object_helpers.h"
#include "game/geo_misc.h"
#include "game/camera.h"
#include "game/moving_texture.h"
#include "game/screen_transition.h"
#include "game/paintings.h"

#include "make_const_nonconst.h"

#include "levels/castle_inside/header.h"

#include "levels/castle_inside/star_door/geo.inc.c"
#include "levels/castle_inside/trap_door/geo.inc.c"
#include "levels/castle_inside/areas/1/geo.inc.c"
#include "levels/castle_inside/areas/2/pendulum/geo.inc.c" // Another weird case
#include "levels/castle_inside/clock_minute_hand/geo.inc.c"
#include "levels/castle_inside/clock_hour_hand/geo.inc.c"
#include "levels/castle_inside/areas/2/geo.inc.c"
#include "levels/castle_inside/water_level_pillar/geo.inc.c"
#include "levels/castle_inside/areas/3/geo.inc.c"

#include "levels/castle_inside/areas/4/guest_geos.inc.c"
#include "levels/castle_inside/areas/4/geo.inc.c"
#include "levels/castle_inside/areas/6/geo.inc.c"

const GeoLayout castle_mirror_void_geo[] = {
    GEO_NODE_SCREEN_AREA(10, SCREEN_CENTER_X, SCREEN_CENTER_Y, SCREEN_CENTER_X, SCREEN_CENTER_Y),
    GEO_OPEN_NODE(),
    GEO_ZBUFFER(0),
    GEO_OPEN_NODE(),
    GEO_NODE_ORTHO(100),
    GEO_OPEN_NODE(),
    GEO_BACKGROUND_COLOR(0x0001),
    GEO_CLOSE_NODE(),
    GEO_CLOSE_NODE(),
    GEO_ZBUFFER(1),
    GEO_OPEN_NODE(),
    GEO_CAMERA_FRUSTUM_WITH_FUNC(64, 50, 8000, geo_camera_fov),
    GEO_OPEN_NODE(),
    GEO_CAMERA(CAMERA_MODE_FREE_ROAM, 0, 1000, 1000, 0, 0, 0, geo_camera_main),
    GEO_OPEN_NODE(),
    GEO_RENDER_OBJ(),
    GEO_CLOSE_NODE(),
    GEO_CLOSE_NODE(),
    GEO_CLOSE_NODE(),
    GEO_CLOSE_NODE(),
    GEO_END(),
};
