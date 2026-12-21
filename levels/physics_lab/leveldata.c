#include <ultra64.h>
#include "sm64.h"
#include "surface_terrains.h"
#include "textures.h"
#include "make_const_nonconst.h"
#include "levels/physics_lab/header.h"

#include "levels/physics_lab/model.inc.c"
#include "levels/physics_lab/collision.inc.c"
#define PHYSICS_LAB_SHARED_ENEMY_TEXTURES
#include "levels/physics_lab/enemy_assets.inc.c"
#undef PHYSICS_LAB_SHARED_ENEMY_TEXTURES
