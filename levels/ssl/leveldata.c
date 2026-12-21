#include <PR/ultratypes.h>
#include <PR/gbi.h>

#include "dialog_ids.h"
#include "level_misc_macros.h"
#include "macros.h"
#include "macro_preset_names.h"
#include "moving_texture_macros.h"
#include "special_preset_names.h"
#include "surface_terrains.h"
#include "textures.h"
#include "types.h"

#include "make_const_nonconst.h"
#include "levels/ssl/shared_textures.h"

// LEVEL DATA
#include "levels/ssl/texture.inc.c"
// This is an oddity, but it is assumed this because of the likelyhood SSL's
// course used to be smaller in a prototype build and that moving areas around
// caused this discrepency. (See the 3 Star Course theory)
// The outdoor moving sand also branches to display lists in this file.
#include "levels/ssl/areas/2/4/model.inc.c"
#include "levels/ssl/areas/1/collision.inc.c"
#include "levels/ssl/areas/1/macro.inc.c"
#include "levels/ssl/pyramid_top/collision.inc.c"
#include "levels/ssl/tox_box/collision.inc.c"
#include "levels/ssl/areas/1/movtext.inc.c"
#include "levels/ssl/areas/2/collision.inc.c"
#include "levels/ssl/areas/3/collision.inc.c"
#include "levels/ssl/areas/2/macro.inc.c"
#include "levels/ssl/areas/3/macro.inc.c"
#include "levels/ssl/grindel/collision.inc.c"
#include "levels/ssl/spindel/collision.inc.c"
#include "levels/ssl/moving_pyramid_wall/collision.inc.c"
#include "levels/ssl/pyramid_elevator/collision.inc.c"
#include "levels/ssl/eyerok_col/collision.inc.c"
#include "levels/ssl/areas/2/movtext.inc.c"
