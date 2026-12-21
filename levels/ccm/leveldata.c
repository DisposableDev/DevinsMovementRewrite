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
#include "levels/ccm/shared_textures.h"

/* The area loader retains terrain and respawn data across area changes. */
#include "levels/ccm/areas/1/collision.inc.c"
#include "levels/ccm/areas/1/macro.inc.c"
#include "levels/ccm/ropeway_lift/collision.inc.c"
#include "levels/ccm/areas/1/trajectory.inc.c"
#include "levels/ccm/areas/1/movtext.inc.c"
#include "levels/ccm/areas/2/collision.inc.c"
#include "levels/ccm/areas/2/macro.inc.c"
#include "levels/ccm/areas/2/trajectory.inc.c"
