#include "game/bowser_arena.h"
#include "player_stats.h"
#include <PR/ultratypes.h>

#include "sm64.h"
#include "game/collision_profile.h"
#include "area.h"
#include "behavior_actions.h"
#include "behavior_data.h"
#include "camera.h"
#include "debug.h"
#include "dialog_ids.h"
#include "engine/behavior_script.h"
#include "engine/geo_layout.h"
#include "engine/math_util.h"
#include "engine/surface_collision.h"
#include "engine/surface_load.h"
#include "engine/surface_query.h"
#include "game_init.h"
#include "game_options.h"
#include "helper_macros.h"
#include "hud.h"
#include "ingame_menu.h"
#include "interaction.h"
#include "level_table.h"
#include "level_update.h"
#include "liquid_particles.h"
#include "mario.h"
#include "mario_moving_collision_math.h"
#include "mario_actions_cutscene.h"
#include "memory.h"
#include "obj_behaviors.h"
#include "object_constants.h"
#include "object_helpers.h"
#include "object_list_processor.h"
#include "object_platform_motion.h"
#include "particle_budget.h"
#include "physics_lab.h"
#include "rendering_graph_node.h"
#include "spawn_object.h"
#include "spawn_sound.h"

static s32 clear_move_flag(u32 *bitSet, s32 flag);

Gfx *geo_update_projectile_pos_from_parent(s32 callContext, UNUSED struct GraphNode *node, Mat4 mtx) {
    if (callContext == GEO_CONTEXT_RENDER) {
        struct Object *projObj = (struct Object *)
            gCurGraphNodeObject; // HACKERSM64_DO: change global type to Object pointer
        if (projObj->prevObj) {
            obj_update_pos_from_parent_transformation(mtx, projObj->prevObj);
            obj_set_gfx_pos_from_pos(projObj->prevObj);
        }
    }
    return NULL;
}

// Pure color state is immutable; object/layer state is still updated by the callback.
static const Gfx sTransparencyEnvironmentLists[256][2] = {
    { gsDPSetEnvColor(255, 255, 255, 0), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 1), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 2), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 3), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 4), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 5), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 6), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 7), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 8), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 9), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 10), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 11), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 12), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 13), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 14), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 15), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 16), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 17), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 18), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 19), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 20), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 21), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 22), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 23), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 24), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 25), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 26), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 27), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 28), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 29), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 30), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 31), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 32), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 33), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 34), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 35), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 36), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 37), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 38), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 39), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 40), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 41), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 42), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 43), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 44), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 45), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 46), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 47), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 48), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 49), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 50), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 51), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 52), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 53), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 54), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 55), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 56), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 57), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 58), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 59), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 60), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 61), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 62), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 63), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 64), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 65), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 66), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 67), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 68), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 69), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 70), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 71), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 72), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 73), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 74), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 75), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 76), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 77), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 78), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 79), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 80), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 81), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 82), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 83), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 84), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 85), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 86), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 87), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 88), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 89), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 90), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 91), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 92), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 93), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 94), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 95), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 96), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 97), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 98), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 99), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 100), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 101), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 102), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 103), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 104), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 105), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 106), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 107), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 108), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 109), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 110), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 111), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 112), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 113), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 114), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 115), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 116), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 117), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 118), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 119), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 120), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 121), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 122), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 123), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 124), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 125), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 126), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 127), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 128), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 129), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 130), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 131), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 132), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 133), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 134), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 135), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 136), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 137), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 138), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 139), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 140), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 141), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 142), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 143), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 144), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 145), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 146), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 147), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 148), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 149), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 150), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 151), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 152), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 153), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 154), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 155), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 156), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 157), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 158), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 159), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 160), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 161), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 162), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 163), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 164), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 165), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 166), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 167), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 168), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 169), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 170), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 171), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 172), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 173), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 174), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 175), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 176), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 177), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 178), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 179), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 180), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 181), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 182), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 183), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 184), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 185), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 186), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 187), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 188), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 189), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 190), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 191), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 192), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 193), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 194), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 195), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 196), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 197), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 198), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 199), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 200), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 201), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 202), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 203), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 204), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 205), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 206), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 207), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 208), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 209), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 210), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 211), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 212), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 213), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 214), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 215), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 216), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 217), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 218), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 219), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 220), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 221), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 222), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 223), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 224), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 225), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 226), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 227), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 228), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 229), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 230), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 231), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 232), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 233), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 234), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 235), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 236), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 237), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 238), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 239), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 240), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 241), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 242), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 243), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 244), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 245), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 246), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 247), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 248), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 249), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 250), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 251), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 252), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 253), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 254), gsSPEndDisplayList() },
    { gsDPSetEnvColor(255, 255, 255, 255), gsSPEndDisplayList() },
};

Gfx *geo_update_layer_transparency(s32 callContext, struct GraphNode *node, UNUSED void *context) {
    Gfx *dlStart = NULL;

    if (callContext == GEO_CONTEXT_RENDER) {
        struct Object *objectGraphNode = (struct Object *) gCurGraphNodeObject;
        struct GraphNodeGenerated *currentGraphNode = (struct GraphNodeGenerated *) node;
        s32 parameter = currentGraphNode->parameter;

        if (gCurGraphNodeHeldObject != NULL) {
            objectGraphNode = gCurGraphNodeHeldObject->objNode;
        }

        s32 objectOpacity = objectGraphNode->oOpacity;
#ifdef OBJ_OPACITY_BY_CAM_DIST
        if (gCurGraphNodeHeldObject == NULL
            && (objectGraphNode->oFlags & OBJ_FLAG_OPACITY_FROM_CAMERA_DIST)
            && sCurrPlayMode == PLAY_MODE_PAUSED && game_options_get(GO_PAUSED_CAMERA)) {
            // The scene graph has already transformed this object with the paused camera.
            objectOpacity = obj_opacity_from_cam_depth(-objectGraphNode->header.gfx.cameraToObject[2]);
        }
#endif

        if (objectOpacity == 0xFF) {
            if (parameter == GEO_TRANSPARENCY_MODE_DECAL) {
                SET_GRAPH_NODE_LAYER(currentGraphNode->fnNode.node.flags, LAYER_TRANSPARENT_DECAL);
            } else {
                SET_GRAPH_NODE_LAYER(currentGraphNode->fnNode.node.flags, LAYER_OPAQUE);
            }

            objectGraphNode->oAnimState = TRANSPARENCY_ANIM_STATE_OPAQUE;
        } else {
            if (parameter == GEO_TRANSPARENCY_MODE_DECAL) {
                SET_GRAPH_NODE_LAYER(currentGraphNode->fnNode.node.flags, LAYER_TRANSPARENT_DECAL);
            } else if (parameter == GEO_TRANSPARENCY_MODE_INTER) {
                SET_GRAPH_NODE_LAYER(currentGraphNode->fnNode.node.flags, LAYER_TRANSPARENT_INTER);
            } else {
                SET_GRAPH_NODE_LAYER(currentGraphNode->fnNode.node.flags, LAYER_TRANSPARENT);
            }

            objectGraphNode->oAnimState = TRANSPARENCY_ANIM_STATE_TRANSPARENT;

            if (objectOpacity == 0x00 && segmented_to_virtual(bhvBowser) == objectGraphNode->behavior) {
                objectGraphNode->oAnimState = BOWSER_ANIM_STATE_INVISIBLE;
            }

            if (parameter != GEO_TRANSPARENCY_MODE_NO_DITHER
                && (objectGraphNode->activeFlags & ACTIVE_FLAG_DITHERED_ALPHA)) {
                dlStart = alloc_display_list(sizeof(Gfx) * 3);
            }
        }
        if (dlStart == NULL) {
            return (Gfx *) sTransparencyEnvironmentLists[(u8) objectOpacity];
        }
        gDPSetAlphaCompare(&dlStart[0], G_AC_DITHER);
        gDPSetEnvColor(&dlStart[1], 255, 255, 255, objectOpacity);
        gSPEndDisplayList(&dlStart[2]);
    }

    return dlStart;
}

Gfx *geo_update_small_water_splash_opacity(s32 callContext, struct GraphNode *node,
                                           UNUSED void *context) {
    if (callContext == GEO_CONTEXT_RENDER) {
        struct GraphNodeGenerated *generated = (struct GraphNodeGenerated *) node;
        Gfx *dl = alloc_display_list(sizeof(Gfx) * 2);
        if (dl == NULL) {
            return NULL;
        }
        SET_GRAPH_NODE_LAYER(generated->fnNode.node.flags, LAYER_TRANSPARENT);
        struct Object *obj = gCurGraphNodeObjectNode;
        u8 red = 255;
        u8 green = 255;
        u8 blue = 255;
        if (obj->oAction == WATER_DROPLET_ACT_SLIDE_KICK
            && obj->oBehParams2ndByte == LIQUID_PARTICLE_LAVA) {
            red = LIQUID_PARTICLE_LAVA_R;
            green = LIQUID_PARTICLE_LAVA_G;
            blue = LIQUID_PARTICLE_LAVA_B;
        } else if (obj->oAction == WATER_DROPLET_ACT_SLIDE_KICK
                   && obj->oBehParams2ndByte == LIQUID_PARTICLE_COLD_WATER) {
            red = LIQUID_PARTICLE_COLD_R;
            green = LIQUID_PARTICLE_COLD_G;
            blue = LIQUID_PARTICLE_COLD_B;
        }
        gDPSetEnvColor(dl, red, green, blue, obj->oOpacity);
        gSPEndDisplayList(dl + 1);
        return dl;
    }
    return NULL;
}

Gfx *geo_switch_anim_state(s32 callContext, struct GraphNode *node, UNUSED void *context) {
    if (callContext == GEO_CONTEXT_RENDER) {
        struct Object *obj = gCurGraphNodeObjectNode;

        // move to a local var because GraphNodes are passed in all geo functions.
        // cast the pointer.
        struct GraphNodeSwitchCase *switchCase = (struct GraphNodeSwitchCase *) node;

        if (gCurGraphNodeHeldObject != NULL) {
            obj = gCurGraphNodeHeldObject->objNode;
        }

        // if the case is greater than the number of cases, set to 0 to avoid overflowing
        // the switch.
        if (obj->oAnimState >= switchCase->numCases) {
            obj->oAnimState = 0;
        }

        // assign the case number for execution.
        switchCase->selectedCase = obj->oAnimState;
    }

    return NULL;
}

// Transparency callbacks use oAnimState, so wave geometry selects the encounter preset directly.
Gfx *geo_switch_bowser_wave(s32 callContext, struct GraphNode *node, UNUSED void *context) {
    if (callContext == GEO_CONTEXT_RENDER) {
        struct GraphNodeSwitchCase *switchCase = (struct GraphNodeSwitchCase *) node;
        if (game_options_get(GO_BOWSER_FIGHTS) == 1) {
            switchCase->selectedCase = 1;
        } else if (gCurrLevelNum == LEVEL_BOWSER_3) {
            struct Object *obj = gCurGraphNodeObjectNode;
            switchCase->selectedCase = obj->oBehParams2ndByte == BOWSER_SHOCKWAVE_HEAVY
                                               || obj->oBehParams2ndByte == BOWSER_SHOCKWAVE_DELAYED
                                           ? 3
                                           : 2;
        } else {
            switchCase->selectedCase = 0;
        }
    }
    return NULL;
}

// The walk animation crosses the narrow doorway floor before the leaf closes.
// Keep the combined geometry through early control release, without changing
// the room used for enemy updates, collision or sound.
static RoomData door_render_room(RoomData room, s32 numCases) {
    // Room 8 normally includes the upstairs hall. Keep only the mirror side
    // while walking through the secret door, even after crossing its floor.
    if (gCastleMirrorVoidDoor != NULL) {
        return 3;
    }
    const struct Object *door = gMarioState->usedObj;
    if (door == NULL || door->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        return room;
    }
    if (door->behavior == segmented_to_virtual(bhvDoor)) {
        if (door->oAction != DOOR_ACT_PULLED && door->oAction != DOOR_ACT_PUSHED) {
            return room;
        }
    } else if (door->behavior != segmented_to_virtual(bhvStarDoor)
               || door->oAction < STAR_DOOR_ACT_OPENING || door->oAction > STAR_DOOR_ACT_CLOSING) {
        return room;
    }
    if (door->oDoorSelfRoom > 0 && door->oDoorSelfRoom <= numCases
        && door->oDoorSelfRoom != door->oDoorForwardRoom
        && door->oDoorSelfRoom != door->oDoorBackwardRoom
        && (room == door->oDoorForwardRoom || room == door->oDoorBackwardRoom)) {
        return door->oDoorSelfRoom;
    }
    return room;
}

Gfx *geo_switch_area(s32 callContext, struct GraphNode *node, UNUSED void *context) {
    struct GraphNodeSwitchCase *switchCase = (struct GraphNodeSwitchCase *) node;
    RoomData room;

    if (callContext == GEO_CONTEXT_RENDER && gMarioObject != NULL) {
        room = get_room_at_pos(gMarioObject->oPosX, gMarioObject->oPosY, gMarioObject->oPosZ);

        print_debug_top_down_objectinfo("areainfo %d", room);

        if (room > 0) {
            gMarioCurrentRoom = room;
            switchCase->selectedCase = door_render_room(room, switchCase->numCases) - 1;
        }
    } else {
        switchCase->selectedCase = 0;
    }

    return NULL;
}

Gfx *geo_switch_castle_trap_door(s32 callContext, struct GraphNode *node, UNUSED void *context) {
    struct GraphNodeSwitchCase *switchCase = (struct GraphNodeSwitchCase *) node;
    // geo_switch_area draws Bowser's hallway in room 3 and its doorway in room 11.
    switchCase->selectedCase = 0;
    if (callContext == GEO_CONTEXT_RENDER) {
        RoomData room = door_render_room(gMarioCurrentRoom, MAX_NUM_TRANSITION_ROOMS - 1);
        switchCase->selectedCase = room == 3 || room == 11;
    }
    return NULL;
}

void obj_update_pos_from_parent_transformation(Mat4 a0, struct Object *a1) {
    f32 spC = a1->oParentRelativePosX;
    f32 sp8 = a1->oParentRelativePosY;
    f32 sp4 = a1->oParentRelativePosZ;

    a1->oPosX = spC * a0[0][0] + sp8 * a0[1][0] + sp4 * a0[2][0] + a0[3][0];
    a1->oPosY = spC * a0[0][1] + sp8 * a0[1][1] + sp4 * a0[2][1] + a0[3][1];
    a1->oPosZ = spC * a0[0][2] + sp8 * a0[1][2] + sp4 * a0[2][2] + a0[3][2];
}

void create_transformation_from_matrices(Mat4 a0, Mat4 a1, Mat4 a2) {
    f32 spC, sp8, sp4;

    spC = a2[3][0] * a2[0][0] + a2[3][1] * a2[0][1] + a2[3][2] * a2[0][2];
    sp8 = a2[3][0] * a2[1][0] + a2[3][1] * a2[1][1] + a2[3][2] * a2[1][2];
    sp4 = a2[3][0] * a2[2][0] + a2[3][1] * a2[2][1] + a2[3][2] * a2[2][2];

    a0[0][0] = a1[0][0] * a2[0][0] + a1[0][1] * a2[0][1] + a1[0][2] * a2[0][2];
    a0[0][1] = a1[0][0] * a2[1][0] + a1[0][1] * a2[1][1] + a1[0][2] * a2[1][2];
    a0[0][2] = a1[0][0] * a2[2][0] + a1[0][1] * a2[2][1] + a1[0][2] * a2[2][2];

    a0[1][0] = a1[1][0] * a2[0][0] + a1[1][1] * a2[0][1] + a1[1][2] * a2[0][2];
    a0[1][1] = a1[1][0] * a2[1][0] + a1[1][1] * a2[1][1] + a1[1][2] * a2[1][2];
    a0[1][2] = a1[1][0] * a2[2][0] + a1[1][1] * a2[2][1] + a1[1][2] * a2[2][2];

    a0[2][0] = a1[2][0] * a2[0][0] + a1[2][1] * a2[0][1] + a1[2][2] * a2[0][2];
    a0[2][1] = a1[2][0] * a2[1][0] + a1[2][1] * a2[1][1] + a1[2][2] * a2[1][2];
    a0[2][2] = a1[2][0] * a2[2][0] + a1[2][1] * a2[2][1] + a1[2][2] * a2[2][2];

    a0[3][0] = a1[3][0] * a2[0][0] + a1[3][1] * a2[0][1] + a1[3][2] * a2[0][2] - spC;
    a0[3][1] = a1[3][0] * a2[1][0] + a1[3][1] * a2[1][1] + a1[3][2] * a2[1][2] - sp8;
    a0[3][2] = a1[3][0] * a2[2][0] + a1[3][1] * a2[2][1] + a1[3][2] * a2[2][2] - sp4;

    a0[0][3] = 0;
    a0[1][3] = 0;
    a0[2][3] = 0;
    a0[3][3] = 1.0f;
}

void obj_set_held_state(struct Object *obj, const BehaviorScript *heldBehavior) {
    obj->oFlags &= ~(OBJ_FLAG_THROWN_WATER_SPLASH_PENDING | OBJ_FLAG_THROWN_ABOVE_WATER);
    if (heldBehavior == bhvCarrySomethingThrown) {
        obj->oFlags |= OBJ_FLAG_THROWN_WATER_SPLASH_PENDING;
    }
    object_platform_motion_reset(obj);
    obj->parentObj = o;

    if (obj->oFlags & OBJ_FLAG_HOLDABLE) {
        if (heldBehavior == bhvCarrySomethingHeld) {
            obj->oHeldState = HELD_HELD;
        }

        if (heldBehavior == bhvCarrySomethingThrown) {
            obj->oHeldState = HELD_THROWN;
        }

        if (heldBehavior == bhvCarrySomethingDropped) {
            obj->oHeldState = HELD_DROPPED;
        }
    } else {
        obj->curBhvCommand = segmented_to_virtual(heldBehavior);
        obj->bhvStackIndex = 0;
    }
}

// Called before and after behavior movement, covering every native throw mover.
void obj_update_thrown_water_splash(struct Object *obj, s32 afterMovement) {
    if (!(obj->oFlags & OBJ_FLAG_THROWN_WATER_SPLASH_PENDING)) {
        return;
    }
    if (obj->activeFlags & ACTIVE_FLAG_IGNORE_ENV_BOXES) {
        return;
    }

    f32 waterLevel = find_water_level(obj->oPosX, obj->oPosZ);
    if (waterLevel <= FLOOR_LOWER_LIMIT || obj->oPosY > waterLevel) {
        if (afterMovement && obj->oPosY <= obj->oFloorHeight && obj->oVelY <= 0.0f) {
            obj->oFlags &= ~(OBJ_FLAG_THROWN_WATER_SPLASH_PENDING | OBJ_FLAG_THROWN_ABOVE_WATER);
            return;
        }
        obj->oFlags |= OBJ_FLAG_THROWN_ABOVE_WATER;
        return;
    }
    if (!(obj->oFlags & OBJ_FLAG_THROWN_ABOVE_WATER)) {
        // Starting a throw below the surface is not a water-entry impact.
        return;
    }

    // Consume the entry even if the particle budget cannot allocate its splash.
    obj->oFlags &= ~(OBJ_FLAG_THROWN_WATER_SPLASH_PENDING | OBJ_FLAG_THROWN_ABOVE_WATER);
    struct Object *splash = try_spawn_particle(obj, MODEL_WATER_SPLASH, bhvThrownObjectWaterSplash,
                                               PARTICLE_PRIORITY_DROPLET);
    if (splash != NULL) {
        splash->oPosY = waterLevel;
    }
}

f32 lateral_dist_between_objects(struct Object *obj1, struct Object *obj2) {
    register f32 dx = obj1->oPosX - obj2->oPosX;
    register f32 dz = obj1->oPosZ - obj2->oPosZ;

    return sqrtf(sqr(dx) + sqr(dz));
}

f32 dist_between_objects(struct Object *obj1, struct Object *obj2) {
    Vec3f d;
    vec3_diff(d, &obj2->oPosVec, &obj1->oPosVec);
    return vec3_mag(d);
}

// Skip sqrtf
f32 dist_between_objects_squared(struct Object *obj1, struct Object *obj2) {
    Vec3f d;
    vec3_diff(d, &obj2->oPosVec, &obj1->oPosVec);
    return vec3_sumsq(d);
}

void cur_obj_forward_vel_approach_upward(f32 target, f32 increment) {
    if (o->oForwardVel >= target) {
        o->oForwardVel = target;
    } else {
        o->oForwardVel += increment;
    }
}

s32 cur_obj_rotate_yaw_toward(s16 target, s16 increment) {
    s16 startYaw;

    startYaw = (s16) o->oMoveAngleYaw;
    o->oMoveAngleYaw = approach_s16_symmetric(o->oMoveAngleYaw, target, increment);

    if ((o->oAngleVelYaw = (s16) ((s16) o->oMoveAngleYaw - startYaw)) == 0) {
        return TRUE;
    } else {
        return FALSE;
    }
}

s32 obj_angle_to_object(struct Object *obj1, struct Object *obj2) {
    return atan2s(obj2->oPosZ - obj1->oPosZ, obj2->oPosX - obj1->oPosX);
}

s32 obj_turn_toward_object(struct Object *obj, struct Object *target, s16 angleIndex, s16 turnAmount) {
    Vec3f d;
    s16 targetAngle = 0x0;
    s16 startAngle;

    switch (angleIndex) {
        case O_MOVE_ANGLE_PITCH_INDEX:
        case O_FACE_ANGLE_PITCH_INDEX:
            d[0] = target->oPosX - obj->oPosX;
            d[1] = -target->oPosY + obj->oPosY;
            d[2] = target->oPosZ - obj->oPosZ;

            targetAngle = atan2s(sqrtf(sqr(d[0]) + sqr(d[2])), d[1]);
            break;

        case O_MOVE_ANGLE_YAW_INDEX:
        case O_FACE_ANGLE_YAW_INDEX:
            d[0] = target->oPosX - obj->oPosX;
            d[2] = target->oPosZ - obj->oPosZ;

            targetAngle = atan2s(d[2], d[0]);
            break;
    }

    startAngle = o->rawData.asU32[angleIndex];
    o->rawData.asU32[angleIndex] = approach_s16_symmetric(startAngle, targetAngle, turnAmount);
    return targetAngle;
}

void obj_set_parent_relative_pos(struct Object *obj, s16 relX, s16 relY, s16 relZ) {
    obj->oParentRelativePosX = relX;
    obj->oParentRelativePosY = relY;
    obj->oParentRelativePosZ = relZ;
}

void obj_set_pos(struct Object *obj, s16 x, s16 y, s16 z) {
    obj->oPosX = x;
    obj->oPosY = y;
    obj->oPosZ = z;
}

void obj_set_angle(struct Object *obj, s16 pitch, s16 yaw, s16 roll) {
    obj->oFaceAnglePitch = pitch;
    obj->oFaceAngleYaw = yaw;
    obj->oFaceAngleRoll = roll;

    obj->oMoveAnglePitch = pitch;
    obj->oMoveAngleYaw = yaw;
    obj->oMoveAngleRoll = roll;
}

/*
 * Spawns an object at an absolute location with a specified angle.
 */
struct Object *try_spawn_particle_abs_with_rot(struct Object *parent, ModelID32 model,
                                               const BehaviorScript *behavior, s16 x, s16 y, s16 z,
                                               s16 pitch, s16 yaw, s16 roll,
                                               enum ParticlePriority priority) {
    struct Object *obj = try_spawn_particle(parent, model, behavior, priority);
    if (obj != NULL) {
        obj_set_pos(obj, x, y, z);
        obj_set_angle(obj, pitch, yaw, roll);
    }
    return obj;
}

struct Object *spawn_object_abs_with_rot(struct Object *parent, s16 unusedArg, ModelID32 model,
                                         const BehaviorScript *behavior, s16 x, s16 y, s16 z, s16 pitch,
                                         s16 yaw, s16 roll) {
    // 'unusedArg' is unused in the function spawn_object_at_origin()
    struct Object *newObj = spawn_object_at_origin(parent, unusedArg, model, behavior);
    obj_set_pos(newObj, x, y, z);
    obj_set_angle(newObj, pitch, yaw, roll);

    return newObj;
}

/*
 * Spawns an object relative to the parent with a specified angle.
 */
struct Object *spawn_object_rel_with_rot(struct Object *parent, ModelID32 model,
                                         const BehaviorScript *behavior, s16 xOff, s16 yOff, s16 zOff,
                                         s16 pitch, s16 yaw, s16 roll) {
    struct Object *newObj = spawn_object_at_origin(parent, 0, model, behavior);
    newObj->oFlags |= OBJ_FLAG_TRANSFORM_RELATIVE_TO_PARENT;
    obj_set_parent_relative_pos(newObj, xOff, yOff, zOff);
    obj_set_angle(newObj, pitch, yaw, roll);

    return newObj;
}

struct Object *spawn_obj_with_transform_flags(struct Object *parent, ModelID32 model,
                                              const BehaviorScript *behavior) {
    struct Object *newObj = spawn_object(parent, model, behavior);
    newObj->oFlags |=
        OBJ_FLAG_UPDATE_TRANSFORM_FOR_THROW_MATRIX | OBJ_FLAG_SET_THROW_MATRIX_FROM_TRANSFORM;
    return newObj;
}

static struct Object *spawn_water_droplet_with_level(struct Object *parent,
                                                     struct WaterDropletParams *params,
                                                     const s32 *waterLevelOverride) {
    struct Object *droplet =
        try_spawn_particle(parent, params->model, params->behavior, PARTICLE_PRIORITY_DROPLET);
    if (droplet == NULL) {
        return NULL;
    }

    // Flags compose in this order; each selected random operation consumes its own draw.
    if (params->flags & WATER_DROPLET_FLAG_RAND_ANGLE) {
        droplet->oMoveAngleYaw = random_u16();
    }

    if (params->flags & WATER_DROPLET_FLAG_RAND_ANGLE_INCR_BACKWARD) {
        droplet->oMoveAngleYaw = (s16) (droplet->oMoveAngleYaw + 0x8000)
                                 + (s16) random_f32_around_zero(params->moveAngleRange);
    }

    if (params->flags & WATER_DROPLET_FLAG_RAND_ANGLE_INCR_FORWARD) {
        droplet->oMoveAngleYaw =
            (s16) droplet->oMoveAngleYaw + (s16) random_f32_around_zero(params->moveAngleRange);
    }

    if (params->flags & WATER_DROPLET_FLAG_SET_Y_TO_WATER_LEVEL) {
        // Choose the water reference before applying any random position offsets.
        droplet->oPosY = waterLevelOverride != NULL ? *waterLevelOverride
                                                    : find_water_level(droplet->oPosX, droplet->oPosZ);
    }

    if (params->flags & WATER_DROPLET_FLAG_RAND_OFFSET_XZ) {
        obj_translate_xz_random(droplet, params->moveRange);
    }

    if (params->flags & WATER_DROPLET_FLAG_RAND_OFFSET_XYZ) {
        obj_translate_xyz_random(droplet, params->moveRange);
    }

    droplet->oForwardVel = random_float() * params->randForwardVelScale + params->randForwardVelOffset;
    droplet->oVelY = random_float() * params->randYVelScale + params->randYVelOffset;

    f32 randomScale = random_float() * params->randSizeScale + params->randSizeOffset;
    obj_scale(droplet, randomScale);

    return droplet;
}

struct Object *spawn_water_droplet(struct Object *parent, struct WaterDropletParams *params) {
    return spawn_water_droplet_with_level(parent, params, NULL);
}

struct Object *spawn_water_droplet_at_water_level(struct Object *parent,
                                                  struct WaterDropletParams *params, s32 waterLevel) {
    return spawn_water_droplet_with_level(parent, params, &waterLevel);
}

static void init_spawned_object_graphics(struct Object *obj, struct Object *parent, ModelID32 model,
                                         const BehaviorScript *behavior) {
    obj->header.gfx.areaIndex = parent->header.gfx.areaIndex;
    obj->header.gfx.activeAreaIndex = parent->header.gfx.areaIndex;
    model = physics_lab_actor_model(behavior, model);
    geo_obj_init(&obj->header.gfx, gLoadedGraphNodes[model], gVec3fZero, gVec3sZero);
}

static inline struct Object *spawn_resolved_object(struct Object *parent, ModelID32 model,
                                                   const BehaviorScript *behaviorAddr) {
    struct Object *obj = create_object_for_parent(behaviorAddr, parent);

    obj->parentObj = parent;
    obj->bowserArenaOwner = parent->bowserArenaOwner;
    init_spawned_object_graphics(obj, parent, model, behaviorAddr);

    return obj;
}

struct Object *spawn_object_at_origin(struct Object *parent, UNUSED s32 unusedArg, ModelID32 model,
                                      const BehaviorScript *behavior) {
    const BehaviorScript *behaviorAddr = segmented_to_virtual(behavior);
    struct Object *obj = spawn_resolved_object(parent, model, behaviorAddr);

    if (model == MODEL_STAR
        && (behaviorAddr == segmented_to_virtual(bhvStar)
            || behaviorAddr == segmented_to_virtual(bhvStarSpawnCoordinates)
            || behaviorAddr == segmented_to_virtual(bhvSpawnedStar)
            || behaviorAddr == segmented_to_virtual(bhvSpawnedStarNoLevelExit)
            || behaviorAddr == segmented_to_virtual(bhvGrandStar))) {
        hud_reveal_for_spawned_star();
    }

    return obj;
}

struct Object *spawn_object(struct Object *parent, ModelID32 model, const BehaviorScript *behavior) {
    struct Object *obj = spawn_object_at_origin(parent, 0, model, behavior);

    obj_copy_pos_and_angle(obj, parent);

    return obj;
}

struct Object *try_spawn_particle(struct Object *parent, ModelID32 model,
                                  const BehaviorScript *behavior, enum ParticlePriority priority) {
    const BehaviorScript *behaviorAddr = segmented_to_virtual(behavior);
    struct Object *obj = try_create_particle(behaviorAddr, parent, priority);
    if (obj == NULL) {
        return NULL;
    }
    obj->parentObj = parent;
    init_spawned_object_graphics(obj, parent, model, behaviorAddr);
    obj_copy_pos_and_angle(obj, parent);
    return obj;
}

struct Object *try_to_spawn_object(s16 offsetY, f32 scale, struct Object *parent, ModelID32 model,
                                   const BehaviorScript *behavior) {
    enum ParticlePriority priority = particle_budget_priority(segmented_to_virtual(behavior));
    struct Object *obj;
    if (priority != PARTICLE_PRIORITY_PROTECTED) {
        obj = try_spawn_particle(parent, model, behavior, priority);
    } else if (gFreeObjectList.next != NULL) {
        obj = spawn_object(parent, model, behavior);
    } else {
        return NULL;
    }
    if (obj != NULL) {
        obj->oPosY += offsetY;
        obj_scale(obj, scale);
    }
    return obj;
}

struct Object *spawn_object_with_scale(struct Object *parent, ModelID32 model,
                                       const BehaviorScript *behavior, f32 scale) {
    struct Object *obj = spawn_object_at_origin(parent, 0, model, behavior);

    obj_copy_pos_and_angle(obj, parent);
    obj_scale(obj, scale);

    return obj;
}

static void obj_build_relative_transform(struct Object *obj) {
    obj_build_transform_from_pos_and_angle(obj, O_PARENT_RELATIVE_POS_INDEX, O_FACE_ANGLE_INDEX);
    obj_translate_local(obj, O_POS_INDEX, O_PARENT_RELATIVE_POS_INDEX);
}

struct Object *try_spawn_particle_relative(s16 behaviorParam, s16 relativePosX, s16 relativePosY,
                                           s16 relativePosZ, f32 scale, struct Object *parent,
                                           ModelID32 model, const BehaviorScript *behavior,
                                           enum ParticlePriority priority) {
    struct Object *obj = try_spawn_particle(parent, model, behavior, priority);
    if (obj != NULL) {
        obj_set_parent_relative_pos(obj, relativePosX, relativePosY, relativePosZ);
        obj_build_relative_transform(obj);
        obj->oBehParams2ndByte = behaviorParam;
        SET_BPARAM2(obj->oBehParams, behaviorParam);
        obj_scale(obj, scale);
    }
    return obj;
}

struct Object *spawn_object_relative(s16 behaviorParam, s16 relativePosX, s16 relativePosY,
                                     s16 relativePosZ, struct Object *parent, ModelID32 model,
                                     const BehaviorScript *behavior) {
    struct Object *obj = spawn_object_at_origin(parent, 0, model, behavior);

    obj_copy_pos_and_angle(obj, parent);
    obj_set_parent_relative_pos(obj, relativePosX, relativePosY, relativePosZ);
    obj_build_relative_transform(obj);

    obj->oBehParams2ndByte = behaviorParam;
    SET_BPARAM2(obj->oBehParams, behaviorParam);

    return obj;
}

struct Object *try_spawn_coin_formation_member(s16 slot, Vec3i offset, struct Object *parent) {
    const BehaviorScript *behavior = segmented_to_virtual(bhvCoinFormationSpawnedCoin);
    struct Object *obj = try_create_object_for_parent(behavior, parent);
    if (obj != NULL) {
        obj->parentObj = parent;
        obj->bowserArenaOwner = parent->bowserArenaOwner;
        init_spawned_object_graphics(obj, parent, MODEL_YELLOW_COIN, behavior);
        obj_copy_pos_and_angle(obj, parent);
        obj_set_parent_relative_pos(obj, offset[0], offset[1], offset[2]);
        obj_build_relative_transform(obj);
        obj->oBehParams2ndByte = slot;
        SET_BPARAM2(obj->oBehParams, slot);
    }
    return obj;
}

void spawn_bowser_ground_flame(struct Object *parent) {
    const BehaviorScript *behavior = segmented_to_virtual(bhvFlameLargeBurningOut);
    struct Object *obj = spawn_resolved_object(parent, MODEL_RED_FLAME, behavior);
    obj_copy_pos_and_angle(obj, parent);
    obj->oBehParams |= parent->oBehParams & BOWSER_FLAME_DOUBLE_LIFETIME;
}

void spawn_bowser_flame_split(struct Object *parent, s32 count) {
    // Resolve the shared script once, preserving allocation and child update order.
    const BehaviorScript *behavior = segmented_to_virtual(bhvFlameFloatingLanding);
    for (s32 i = 0; i < count; ++i) {
        struct Object *obj = spawn_resolved_object(parent, MODEL_RED_FLAME, behavior);
        obj_copy_pos_and_angle(obj, parent);
        obj_set_parent_relative_pos(obj, 0, 0, 0);
        obj_build_relative_transform(obj);
        obj->oBehParams2ndByte = 0;
        SET_BPARAM2(obj->oBehParams, 0);
        obj_scale(obj, 5.0f);
    }
}

struct Object *spawn_object_relative_with_scale(s16 behaviorParam, s16 relativePosX, s16 relativePosY,
                                                s16 relativePosZ, f32 scale, struct Object *parent,
                                                ModelID32 model, const BehaviorScript *behavior) {
    struct Object *obj = spawn_object_relative(behaviorParam, relativePosX, relativePosY, relativePosZ,
                                               parent, model, behavior);
    obj_scale(obj, scale);

    return obj;
}

void cur_obj_move_using_vel(void) {
    vec3f_add(&o->oPosVec, &o->oVelVec);
}

void obj_copy_graph_y_offset(struct Object *dst, struct Object *src) {
    dst->oGraphYOffset = src->oGraphYOffset;
}

void obj_copy_pos_and_angle(struct Object *dst, struct Object *src) {
    obj_copy_pos(dst, src);
    obj_copy_angle(dst, src);
}

void obj_copy_pos(struct Object *dst, struct Object *src) {
    vec3f_copy(&dst->oPosVec, &src->oPosVec);
}

void obj_copy_angle(struct Object *dst, struct Object *src) {
    vec3i_copy(&dst->oMoveAngleVec, &src->oMoveAngleVec);
    vec3i_copy(&dst->oFaceAngleVec, &src->oFaceAngleVec);
}

void obj_set_gfx_pos_from_pos(struct Object *obj) {
    vec3f_copy(obj->header.gfx.pos, &obj->oPosVec);
}

void obj_init_animation(struct Object *obj, s32 animIndex) {
    struct Animation **anims = obj->oAnimations;
    geo_obj_init_animation(&obj->header.gfx, &anims[animIndex]);
}

void obj_apply_scale_to_transform(struct Object *obj) {
    Vec3f scale;
    vec3f_copy(scale, obj->header.gfx.scale);
    vec3_scale(obj->transform[0], scale[0]);
    vec3_scale(obj->transform[1], scale[1]);
    vec3_scale(obj->transform[2], scale[2]);
}

void obj_copy_scale(struct Object *dst, struct Object *src) {
    vec3f_copy(dst->header.gfx.scale, src->header.gfx.scale);
}

void obj_scale_xyz(struct Object *obj, f32 xScale, f32 yScale, f32 zScale) {
    vec3f_set(obj->header.gfx.scale, xScale, yScale, zScale);
}

void obj_scale(struct Object *obj, f32 scale) {
    vec3_same(obj->header.gfx.scale, scale);
}

void cur_obj_scale(f32 scale) {
    vec3_same(o->header.gfx.scale, scale);
}

void cur_obj_init_animation(s32 animIndex) {
    struct Animation **anims = o->oAnimations;
    geo_obj_init_animation(&o->header.gfx, &anims[animIndex]);
}

void cur_obj_init_animation_with_sound(s32 animIndex) {
    struct Animation **anims = o->oAnimations;
    geo_obj_init_animation(&o->header.gfx, &anims[animIndex]);
    o->oSoundStateID = animIndex;
}

void cur_obj_init_animation_with_accel_and_sound(s32 animIndex, f32 accel) {
    struct Animation **anims = o->oAnimations;
    s32 animAccel = (s32) (accel * 65536.0f);
    geo_obj_init_animation_accel(&o->header.gfx, &anims[animIndex], animAccel);
    o->oSoundStateID = animIndex;
}

void obj_init_animation_with_sound(struct Object *obj, const struct Animation *const *animations,
                                   s32 animIndex) {
    struct Animation **anims = physics_lab_actor_asset(obj->behavior, animations);
    obj->oAnimations = anims;
    geo_obj_init_animation(&obj->header.gfx, &anims[animIndex]);
    obj->oSoundStateID = animIndex;
}

void cur_obj_enable_rendering_and_become_tangible(struct Object *obj) {
    obj->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
    obj->oIntangibleTimer = 0;
}

void cur_obj_enable_rendering(void) {
    o->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
}

void cur_obj_disable_rendering_and_become_intangible(struct Object *obj) {
    obj->header.gfx.node.flags &= ~GRAPH_RENDER_ACTIVE;
    obj->oIntangibleTimer = -1;
}

void cur_obj_disable_rendering(void) {
    o->header.gfx.node.flags &= ~GRAPH_RENDER_ACTIVE;
}

void cur_obj_unhide(void) {
    o->activeFlags &= ~ACTIVE_FLAG_BLINKING;
    o->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
}

void cur_obj_hide(void) {
    o->activeFlags &= ~ACTIVE_FLAG_BLINKING;
    o->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
}

void obj_set_blink_phase(struct Object *obj, s32 dim) {
    // Retain the logical visibility flag used by gameplay; only rendering softens it.
    COND_BIT(dim, obj->header.gfx.node.flags, GRAPH_RENDER_INVISIBLE);
    COND_BIT(dim && obj->activeFlags != ACTIVE_FLAG_DEACTIVATED, obj->activeFlags,
             ACTIVE_FLAG_BLINKING);
}

void obj_set_disappearing_box_blink(struct Object *obj, s32 warningAge) {
    s32 phaseBit = game_options_get(GO_FLASHING) ? 8 : 1;
    obj_set_blink_phase(obj, warningAge >= 0 && (warningAge & phaseBit));
}

void cur_obj_set_pos_relative(struct Object *other, f32 dleft, f32 dy, f32 dforward) {
    f32 facingZ = coss(other->oMoveAngleYaw);
    f32 facingX = sins(other->oMoveAngleYaw);

    f32 dz = dforward * facingZ - dleft * facingX;
    f32 dx = dforward * facingX + dleft * facingZ;

    o->oMoveAngleYaw = other->oMoveAngleYaw;

    o->oPosX = other->oPosX + dx;
    o->oPosY = other->oPosY + dy;
    o->oPosZ = other->oPosZ + dz;
}

UNUSED void cur_obj_unused_init_on_floor(void) {
    cur_obj_enable_rendering();

    o->oPosY = find_floor_height(o->oPosX, o->oPosY, o->oPosZ);
    if (o->oPosY < FLOOR_LOWER_LIMIT_MISC) {
        cur_obj_set_pos_relative(o->parentObj, 0.0f, 0.0f, -70.0f);
        o->oPosY = find_floor_height(o->oPosX, o->oPosY, o->oPosZ);
    }
}

u32 get_object_list_from_behavior(const BehaviorScript *behavior) {
    u32 objectList;

    // If the first behavior command is "begin", then get the object list header
    // from there
    if ((behavior[0] >> 24) == 0) {
        objectList = (behavior[0] >> 16) & 0xFFFF;
    } else {
        objectList = OBJ_LIST_DEFAULT;
    }

    return objectList;
}

struct Object *cur_obj_nearest_object_with_behavior(const BehaviorScript *behavior) {
    f32 dist;
    return cur_obj_find_nearest_object_with_behavior(behavior, &dist);
}

f32 cur_obj_dist_to_nearest_object_with_behavior(const BehaviorScript *behavior) {
    f32 dist;
    if (cur_obj_find_nearest_object_with_behavior(behavior, &dist) == NULL) {
        dist = 15000.0f;
    }
    return dist;
}

struct Object *cur_obj_find_nearest_object_with_behavior(const BehaviorScript *behavior, f32 *dist) {
    uintptr_t *behaviorAddr = segmented_to_virtual(behavior);
    struct ObjectNode *listHead = &gObjectLists[get_object_list_from_behavior(behaviorAddr)];
    struct Object *obj = (struct Object *) listHead->next;
    struct Object *closestObj = NULL;
    f32 minDist = 0x20000;

    while (obj != (struct Object *) listHead) {
        if (obj->behavior == behaviorAddr && obj->activeFlags != ACTIVE_FLAG_DEACTIVATED && obj != o) {
            f32 objDist = dist_between_objects(o, obj);
            if (objDist < minDist) {
                closestObj = obj;
                minDist = objDist;
            }
        }

        obj = (struct Object *) obj->header.next;
    }

    *dist = minDist;
    return closestObj;
}

struct Object *find_unimportant_object(void) {
    return particle_budget_select(PARTICLE_PRIORITY_REQUIRED, NULL);
}

s32 count_unimportant_objects(void) {
    struct ObjectNode *listHead = &gObjectLists[OBJ_LIST_UNIMPORTANT];
    struct ObjectNode *obj = listHead->next;
    s32 count = 0;

    while (listHead != obj) {
        count++;
        obj = obj->next;
    }

    return count;
}

s32 count_objects_with_behavior(const BehaviorScript *behavior) {
    uintptr_t *behaviorAddr = segmented_to_virtual(behavior);
    struct ObjectNode *listHead = &gObjectLists[get_object_list_from_behavior(behaviorAddr)];
    struct ObjectNode *obj = listHead->next;
    s32 count = 0;

    while (listHead != obj) {
        if (((struct Object *) obj)->behavior == behaviorAddr) {
            count++;
        }

        obj = obj->next;
    }

    return count;
}

struct Object *cur_obj_find_nearby_held_actor(const BehaviorScript *behavior, f32 maxDist) {
    const BehaviorScript *behaviorAddr = segmented_to_virtual(behavior);
    struct ObjectNode *listHead = &gObjectLists[OBJ_LIST_GENACTOR];
    struct Object *obj = (struct Object *) listHead->next;
    struct Object *foundObj = NULL;

    while ((struct Object *) listHead != obj) {
        if (obj->behavior == behaviorAddr && obj->activeFlags != ACTIVE_FLAG_DEACTIVATED
            && obj->oHeldState != HELD_FREE && dist_between_objects(o, obj) < maxDist) {
            // This includes the dropped and thrown states. By combining instant
            // release, this allows us to activate mama penguin remotely
            foundObj = obj;
            break;
        }

        obj = (struct Object *) obj->header.next;
    }

    return foundObj;
}

static void cur_obj_reset_timer_and_subaction(void) {
    o->oTimer = 0;
    o->oSubAction = 0;
}

void cur_obj_change_action(s32 action) {
    o->oAction = action;
    o->oPrevAction = action;
    cur_obj_reset_timer_and_subaction();
}

void cur_obj_set_vel_from_mario_vel(f32 min, f32 mul) {
    f32 marioFwdVel = gMarioStates[0].forwardVel;
    f32 minVel = min * mul;

    if (marioFwdVel < minVel) {
        o->oForwardVel = minVel;
    } else {
        o->oForwardVel = marioFwdVel * mul;
    }
}

void cur_obj_reverse_animation(void) {
    if (o->header.gfx.animInfo.animFrame >= 0) {
        o->header.gfx.animInfo.animFrame--;
    }
}

void cur_obj_extend_animation_if_at_end(void) {
    s32 animFrame = o->header.gfx.animInfo.animFrame;
    s32 nearLoopEnd = o->header.gfx.animInfo.curAnim->loopEnd - 2;

    if (animFrame == nearLoopEnd) {
        o->header.gfx.animInfo.animFrame--;
    }
}

s32 cur_obj_check_if_near_animation_end(void) {
    s32 animFrame = o->header.gfx.animInfo.animFrame;
    s32 nearLoopEnd = o->header.gfx.animInfo.curAnim->loopEnd - 2;

    if ((o->header.gfx.animInfo.curAnim->flags & ANIM_FLAG_NOLOOP) && nearLoopEnd + 1 == animFrame) {
        return TRUE;
    }

    return animFrame == nearLoopEnd;
}

s32 cur_obj_check_if_at_animation_end(void) {
    return o->header.gfx.animInfo.animFrame == o->header.gfx.animInfo.curAnim->loopEnd - 1;
}

s32 cur_obj_check_anim_frame(s32 frame) {
    return o->header.gfx.animInfo.animFrame == frame;
}

s32 cur_obj_check_anim_frame_in_range(s32 startFrame, s32 rangeLength) {
    s32 animFrame = o->header.gfx.animInfo.animFrame;

    return animFrame >= startFrame && animFrame < startFrame + rangeLength;
}

s32 cur_obj_check_frame_prior_current_frame(s16 *frame) {
    s16 animFrame = o->header.gfx.animInfo.animFrame;

    while (*frame != -1) {
        if (*frame == animFrame) {
            return TRUE;
        }

        frame++;
    }

    return FALSE;
}

// Doors can make the next room active before control returns to Mario.
s32 mario_is_using_door(void) {
    switch (gMarioStates[0].action) {
        case ACT_PULLING_DOOR:
        case ACT_PUSHING_DOOR:
        case ACT_WARP_DOOR_SPAWN:
        case ACT_UNLOCKING_KEY_DOOR:
        case ACT_UNLOCKING_STAR_DOOR:
        case ACT_ENTERING_STAR_DOOR:
            return TRUE;
        default:
            return FALSE;
    }
}

s32 mario_is_in_air_action(void) {
    return gMarioStates[0].action & ACT_FLAG_AIR;
}

s32 mario_is_dive_sliding(void) {
    return gMarioStates[0].action == ACT_DIVE_SLIDE;
}

void cur_obj_set_y_vel_and_animation(f32 yVel, s32 animIndex) {
    o->oVelY = yVel;
    cur_obj_init_animation_with_sound(animIndex);
}

void cur_obj_unrender_set_action_and_anim(s32 animIndex, s32 action) {
    cur_obj_become_intangible();
    cur_obj_disable_rendering();

    // only set animation if non-negative value
    if (animIndex >= 0) {
        cur_obj_init_animation_with_sound(animIndex);
    }

    o->oAction = action;
}

static void cur_obj_move_after_thrown_or_dropped(f32 forwardVel, f32 velY) {
    o->oMoveFlags = 0;
    o->oFloorHeight = find_floor(o->oPosX, o->oPosY + 160.0f, o->oPosZ, &o->oFloor);

    if (o->oFloorHeight > o->oPosY) {
        o->oPosY = o->oFloorHeight;
    } else if (o->oFloorHeight < FLOOR_LOWER_LIMIT_MISC) {
        //! OoB failsafe
        obj_copy_pos(o, gMarioObject);
        o->oFloorHeight = find_floor(o->oPosX, o->oPosY, o->oPosZ, &o->oFloor);
    }

    o->oForwardVel = forwardVel;
    o->oVelY = velY;

    if (o->oForwardVel != 0) {
        cur_obj_move_y(/*gravity*/ -4.0f, /*bounciness*/ -0.1f, /*buoyancy*/ 2.0f);
    }
}

void cur_obj_get_thrown_or_placed(f32 forwardVel, f32 velY, s32 thrownAction) {
    if (o->behavior == segmented_to_virtual(bhvBowser)) {
        // Interestingly, when bowser is thrown, he is offset slightly to
        // Mario's right
        cur_obj_set_pos_relative(o->parentObj, -41.684f, 85.859f, 321.577f);
    }

    cur_obj_become_tangible();
    cur_obj_enable_rendering();

    o->oHeldState = HELD_FREE;

    if ((o->oInteractionSubtype & INT_SUBTYPE_HOLDABLE_NPC) || forwardVel == 0.0f) {
        cur_obj_move_after_thrown_or_dropped(0.0f, 0.0f);
    } else {
        o->oAction = thrownAction;
        cur_obj_move_after_thrown_or_dropped(forwardVel, velY);
    }
}

void cur_obj_get_dropped(void) {
    cur_obj_become_tangible();
    cur_obj_enable_rendering();

    o->oHeldState = HELD_FREE;
    cur_obj_move_after_thrown_or_dropped(0.0f, 0.0f);
}

void obj_set_model(struct Object *obj, ModelID16 modelID) {
    obj->header.gfx.sharedChild = gLoadedGraphNodes[physics_lab_actor_model(obj->behavior, modelID)];
}

void cur_obj_set_model(ModelID16 modelID) {
    obj_set_model(o, modelID);
}

s32 obj_has_model(struct Object *obj, ModelID16 modelID) {
    return (obj->header.gfx.sharedChild
            == gLoadedGraphNodes[physics_lab_actor_model(obj->behavior, modelID)]);
}

s32 cur_obj_has_model(ModelID16 modelID) {
    return obj_has_model(o, modelID);
}

// HackerSM64 function
ModelID32 obj_get_model_id(struct Object *obj) {
    if (obj->header.gfx.sharedChild != NULL) {
        for (s32 i = MODEL_NONE; i < MODEL_ID_COUNT; i++) {
            if (obj->header.gfx.sharedChild == gLoadedGraphNodes[i]) {
                return i;
            }
        }
    }
    return MODEL_NONE;
}

void mario_set_flag(s32 flag) {
    gMarioStates[0].flags |= flag;
}

s32 cur_obj_clear_interact_status_flag(s32 flag) {
    if (o->oInteractStatus & flag) {
        o->oInteractStatus &= (flag ^ 0xFFFFFFFF);
        return TRUE;
    }
    return FALSE;
}

/**
 * Mark an object to be unloaded at the end of the frame.
 */
void obj_mark_for_deletion(struct Object *obj) {
    // Marking inactive does not stop the caller or unlink the object. Callers
    // that must stop native work need to return explicitly; unload_object handles
    // later resource and reference cleanup.
    obj->activeFlags = ACTIVE_FLAG_DEACTIVATED;
}

void cur_obj_disable(void) {
    cur_obj_disable_rendering();
    cur_obj_hide();
    cur_obj_become_intangible();
}

void cur_obj_become_intangible(void) {
    // When the timer is negative, the object is intangible and the timer
    // doesn't count down
    o->oIntangibleTimer = -1;
}

void cur_obj_become_tangible(void) {
    o->oIntangibleTimer = 0;
}

void obj_become_tangible(struct Object *obj) {
    obj->oIntangibleTimer = 0;
}

void cur_obj_update_floor_height(void) {
    struct Surface *floor;
    o->oFloorHeight = find_floor(o->oPosX, o->oPosY, o->oPosZ, &floor);
}

struct Surface *cur_obj_update_floor_height_and_get_floor(void) {
    struct Surface *floor;
    o->oFloorHeight = find_floor(o->oPosX, o->oPosY, o->oPosZ, &floor);
    return floor;
}

static void apply_drag_to_value(f32 *value, f32 dragStrength) {
    f32 decel;

    if (*value != 0) {
        //! Can overshoot if |*value| > 1 / (dragStrength * 0.0001)
        decel = sqr(*value) * (dragStrength * 0.0001L);

        if (*value > 0) {
            *value -= decel;
            if (*value < 0.001L) {
                *value = 0;
            }
        } else {
            *value += decel;
            if (*value > -0.001L) {
                *value = 0;
            }
        }
    }
}

void cur_obj_apply_drag_xz(f32 dragStrength) {
    apply_drag_to_value(&o->oVelX, dragStrength);
    apply_drag_to_value(&o->oVelZ, dragStrength);
}

// Valid only within a single uninterrupted movement step. Floor lookup truncates
// all three coordinates before querying the current surface lists.
struct StepFloor {
    s32 x, y, z;
    struct Surface *floor;
    f32 height;
};

static ALWAYS_INLINE f32 step_find_floor(struct StepFloor *last, f32 x, f32 y, f32 z,
                                         struct Surface **floor) {
    if (last == NULL) {
        return find_floor(x, y, z, floor);
    }
    if (last->floor != NULL && last->x == (s32) x && last->y == (s32) y && last->z == (s32) z) {
        *floor = last->floor;
        return last->height;
    }
    last->x = x;
    last->y = y;
    last->z = z;
    last->height = find_floor(x, y, z, floor);
    last->floor = *floor;
    return last->height;
}

static ALWAYS_INLINE void cur_obj_move_xz(struct StepFloor *last, f32 steepSlopeNormalY,
                                          s32 careAboutEdgesAndSteepSlopes) {
    struct Surface *intendedFloor;

    f32 intendedX = o->oPosX + o->oVelX;
    f32 intendedZ = o->oPosZ + o->oVelZ;

    f32 intendedFloorHeight = step_find_floor(last, intendedX, o->oPosY, intendedZ, &intendedFloor);
    f32 deltaFloorHeight = intendedFloorHeight - o->oFloorHeight;

    o->oMoveFlags &= ~OBJ_MOVE_HIT_EDGE;

    if (intendedFloor == NULL) {
        o->oMoveFlags |= OBJ_MOVE_HIT_EDGE;
        return;
    }
    if (o->oRoom != -1 && intendedFloor->room != 0 && o->oRoom != intendedFloor->room
        && intendedFloor->room != 18) {
        // Don't leave native room
        return;
    }

    if (intendedFloorHeight < FLOOR_LOWER_LIMIT_MISC) {
        // Don't move into OoB
        o->oMoveFlags |= OBJ_MOVE_HIT_EDGE;
    } else if (deltaFloorHeight < 5.0f) {
        if (!careAboutEdgesAndSteepSlopes) {
            // If we don't care about edges or steep slopes, okay to move
            o->oPosX = intendedX;
            o->oPosZ = intendedZ;
        } else if (deltaFloorHeight < -50.0f && (o->oMoveFlags & OBJ_MOVE_ON_GROUND)) {
            // Don't walk off an edge
            o->oMoveFlags |= OBJ_MOVE_HIT_EDGE;
        } else if (intendedFloor->normal.y > steepSlopeNormalY) {
            // Allow movement onto a slope, provided it's not too steep
            o->oPosX = intendedX;
            o->oPosZ = intendedZ;
        } else {
            // We are likely trying to move onto a steep downward slope
            o->oMoveFlags |= OBJ_MOVE_HIT_EDGE;
        }
    } else if (intendedFloor->normal.y > steepSlopeNormalY || o->oPosY > intendedFloorHeight) {
        // Allow movement upward, provided either:
        // - The target floor is flat enough (e.g. walking up stairs)
        // - We are above the target floor (most likely in the air)
        o->oPosX = intendedX;
        o->oPosZ = intendedZ;
    }
    // We are likely trying to move onto a steep upward slope
}

static void cur_obj_move_update_underwater_flags(void) {
    f32 magnitude;
    if (o->behavior == segmented_to_virtual(bhvYellowCoin) && absf(o->oVelY) >= 0.001f
        && absf(o->oVelY) <= 78.0f) {
        magnitude = absf(o->oVelY);
    } else {
        magnitude = sqrtf(o->oVelY * o->oVelY);
    }
    f32 decelY = (f32) (magnitude * (o->oDragStrength * 7.0f)) / 100.0L;

    if (o->oVelY > 0) {
        o->oVelY -= decelY;
    } else {
        o->oVelY += decelY;
    }

    if (o->oPosY < o->oFloorHeight) {
        o->oPosY = o->oFloorHeight;
        o->oMoveFlags |= OBJ_MOVE_UNDERWATER_ON_GROUND;
    } else {
        o->oMoveFlags |= OBJ_MOVE_UNDERWATER_OFF_GROUND;
    }
}

static void cur_obj_move_update_ground_air_flags(UNUSED f32 gravity, f32 bounciness) {
    o->oMoveFlags &= ~OBJ_MOVE_BOUNCE;

    if (o->oPosY < o->oFloorHeight) {
        // On the first frame that we touch the ground, set OBJ_MOVE_LANDED.
        // On subsequent frames, set OBJ_MOVE_ON_GROUND
        if (!(o->oMoveFlags & OBJ_MOVE_ON_GROUND)) {
            if (clear_move_flag(&o->oMoveFlags, OBJ_MOVE_LANDED)) {
                o->oMoveFlags |= OBJ_MOVE_ON_GROUND;
            } else {
                o->oMoveFlags |= OBJ_MOVE_LANDED;
            }
        }

        o->oPosY = o->oFloorHeight;

        if (o->oVelY < 0.0f) {
            o->oVelY *= bounciness;
        }

        if (o->oVelY > 5.0f) {
            //! This overestimates since velY could be > 5 here
            //! without bounce (e.g. jump into misa).
            o->oMoveFlags |= OBJ_MOVE_BOUNCE;
        }
    } else {
        o->oMoveFlags &= ~OBJ_MOVE_LANDED;
        if (clear_move_flag(&o->oMoveFlags, OBJ_MOVE_ON_GROUND)) {
            o->oMoveFlags |= OBJ_MOVE_LEFT_GROUND;
        }
    }

    o->oMoveFlags &= ~(OBJ_MOVE_ABOVE_LAVA | OBJ_MOVE_ABOVE_DEATH_BARRIER);
    if (o->oFloorType == SURFACE_BURNING) {
        o->oMoveFlags |= OBJ_MOVE_ABOVE_LAVA;
    } else if ((o->oFloorType == SURFACE_DEATH_PLANE) || (o->oFloorType == SURFACE_VERTICAL_WIND)) {
        //! This maybe misses SURFACE_WARP
        o->oMoveFlags |= OBJ_MOVE_ABOVE_DEATH_BARRIER;
    }

    o->oMoveFlags &= ~OBJ_MOVE_MASK_IN_WATER;
}

static f32 cur_obj_move_y_and_get_water_level(f32 gravity, f32 buoyancy) {
    o->oVelY += gravity + buoyancy;
    if (o->oVelY < -78.0f) {
        o->oVelY = -78.0f;
    }

    o->oPosY += o->oVelY;
    if (o->activeFlags & ACTIVE_FLAG_IGNORE_ENV_BOXES) {
        return FLOOR_LOWER_LIMIT;
    }

    return find_water_level(o->oPosX, o->oPosZ);
}

static ALWAYS_INLINE void move_y_impl(f32 gravity, f32 bounciness, f32 buoyancy) {
    object_platform_motion_before_step(o);
    f32 waterLevel;

    o->oMoveFlags &= ~OBJ_MOVE_LEFT_GROUND;

    if (o->oMoveFlags & OBJ_MOVE_AT_WATER_SURFACE) {
        if (o->oVelY > 5.0f) {
            o->oMoveFlags &= ~OBJ_MOVE_MASK_IN_WATER;
            o->oMoveFlags |= OBJ_MOVE_LEAVING_WATER;
        }
    }

    if (!(o->oMoveFlags & OBJ_MOVE_MASK_IN_WATER)) {
        waterLevel = cur_obj_move_y_and_get_water_level(gravity, 0.0f);
        if (o->oPosY > waterLevel) {
            //! We only handle floor collision if the object does not enter
            //  water. This allows e.g. coins to clip through floors if they
            //  enter water on the same frame.
            cur_obj_move_update_ground_air_flags(gravity, bounciness);
        } else {
            o->oMoveFlags |= OBJ_MOVE_ENTERED_WATER;
            o->oMoveFlags &= ~OBJ_MOVE_MASK_ON_GROUND;
        }
    } else {
        o->oMoveFlags &= ~OBJ_MOVE_ENTERED_WATER;

        waterLevel = cur_obj_move_y_and_get_water_level(gravity, buoyancy);
        if (o->oPosY < waterLevel) {
            cur_obj_move_update_underwater_flags();
        } else {
            if (o->oPosY < o->oFloorHeight) {
                o->oPosY = o->oFloorHeight;
                o->oMoveFlags &= ~OBJ_MOVE_MASK_IN_WATER;
            } else {
                o->oPosY = waterLevel;
                o->oVelY = 0.0f;
                o->oMoveFlags &= ~(OBJ_MOVE_UNDERWATER_OFF_GROUND | OBJ_MOVE_UNDERWATER_ON_GROUND);
                o->oMoveFlags |= OBJ_MOVE_AT_WATER_SURFACE;
            }
        }
    }
    COND_BIT(
        (!(o->oMoveFlags
           & (OBJ_MOVE_MASK_ON_GROUND | OBJ_MOVE_AT_WATER_SURFACE | OBJ_MOVE_UNDERWATER_OFF_GROUND))),
        o->oMoveFlags, OBJ_MOVE_IN_AIR);
}

void cur_obj_move_y(f32 gravity, f32 bounciness, f32 buoyancy) {
    move_y_impl(gravity, bounciness, buoyancy);
}

static s32 clear_move_flag(u32 *bitSet, s32 flag) {
    if (*bitSet & flag) {
        *bitSet &= flag ^ 0xFFFFFFFF;
        return TRUE;
    } else {
        return FALSE;
    }
}

void cur_obj_unused_resolve_wall_collisions(f32 offsetY, f32 radius) {
    if (radius > 0.1L) {
        f32_find_wall_collision(&o->oPosX, &o->oPosY, &o->oPosZ, offsetY, radius);
    }
}

void cur_obj_move_xz_using_fvel_and_yaw(void) {
    cur_obj_compute_vel_xz();

    o->oPosX += o->oVelX;
    o->oPosZ += o->oVelZ;
}

void cur_obj_move_y_with_terminal_vel(void) {
    if (o->oVelY < -70.0f) {
        o->oVelY = -70.0f;
    }

    o->oPosY += o->oVelY;
}

void cur_obj_compute_vel_xz(void) {
    // Eighteen equal sectors separate the eight compass and ten coin-ring headings.
    // Keep the exact Bhaskara results (including the cosine sign at a quarter turn).
    // The two sets share 0 and 0x8000, so sectors 8 and 17 are unused.
    static const struct {
        u32 yaw;
        f32 sine, cosine;
    } vectors[18] = {
        { 0, 0x0.0p+0f, 0x1.0p+0f },
        { 6553, 0x1.2dda86p-1f, 0x1.9d8e48p-1f },
        { 0x2000, 0x1.6aaa1cp-1f, 0x1.69696ap-1f },
        { 13107, 0x1.e6b76cp-1f, 0x1.3dcfcap-2f },
        { 0x4000, 0x1.0p+0f, -0x0.0p+0f },
        { 19660, 0x1.e6bb4cp-1f, -0x1.3db802p-2f },
        { 0x6000, 0x1.6aaa1cp-1f, -0x1.69696ap-1f },
        { 26214, 0x1.2de4a6p-1f, -0x1.9d86e4p-1f },
        [9] = { 32768, 0x0.0p+0f, -0x1.0p+0f },
        { 39321, -0x1.2dda86p-1f, -0x1.9d8e48p-1f },
        { 0xA000, -0x1.6aaa1cp-1f, -0x1.69696ap-1f },
        { 45875, -0x1.e6b76cp-1f, -0x1.3dcfcap-2f },
        { 0xC000, -0x1.0p+0f, 0x0.0p+0f },
        { 52428, -0x1.e6bb4cp-1f, 0x1.3db802p-2f },
        { 0xE000, -0x1.6aaa1cp-1f, 0x1.69696ap-1f },
        { 58982, -0x1.2de4a6p-1f, 0x1.9d86e4p-1f },
    };
    u32 yaw = (u16) o->oMoveAngleYaw;
    u32 j = (yaw * 18u) >> 16;
    f32 sine, cosine;
    if (vectors[j].yaw == yaw) {
        sine = vectors[j].sine;
        cosine = vectors[j].cosine;
    } else {
        sincos_bhaskara(yaw, &sine, &cosine);
    }
    o->oVelX = o->oForwardVel * sine;
    o->oVelZ = o->oForwardVel * cosine;
}

f32 increment_velocity_toward_range(f32 value, f32 center, f32 zeroThreshold, f32 increment) {
    f32 relative;
    if ((relative = value - center) > 0) {
        if (relative < zeroThreshold) {
            return 0.0f;
        } else {
            return -increment;
        }
    } else {
        if (relative > -zeroThreshold) {
            return 0.0f;
        } else {
            return increment;
        }
    }
}

s32 obj_check_if_collided_with_object(struct Object *obj1, struct Object *obj2) {
    s32 i;
    for (i = 0; i < obj1->numCollidedObjs; i++) {
        if (obj1->collidedObjs[i] == obj2) {
            return TRUE;
        }
    }

    return FALSE;
}

void cur_obj_set_behavior(const BehaviorScript *behavior) {
    o->behavior = segmented_to_virtual(behavior);
}

void obj_set_behavior(struct Object *obj, const BehaviorScript *behavior) {
    obj->behavior = segmented_to_virtual(behavior);
}

s32 cur_obj_has_behavior(const BehaviorScript *behavior) {
    return (o->behavior == segmented_to_virtual(behavior));
}

s32 obj_has_behavior(struct Object *obj, const BehaviorScript *behavior) {
    return (obj->behavior == segmented_to_virtual(behavior));
}

f32 cur_obj_lateral_dist_from_mario_to_home(void) {
    f32 dx = o->oHomeX - gMarioObject->oPosX;
    f32 dz = o->oHomeZ - gMarioObject->oPosZ;
    return sqrtf(sqr(dx) + sqr(dz));
}

f32 cur_obj_lateral_dist_to_home(void) {
    f32 dx = o->oHomeX - o->oPosX;
    f32 dz = o->oHomeZ - o->oPosZ;
    return sqrtf(sqr(dx) + sqr(dz));
}

s32 cur_obj_outside_home_square(f32 halfLength) {
    if (o->oHomeX - halfLength > o->oPosX) {
        return TRUE;
    }
    if (o->oHomeX + halfLength < o->oPosX) {
        return TRUE;
    }
    if (o->oHomeZ - halfLength > o->oPosZ) {
        return TRUE;
    }
    if (o->oHomeZ + halfLength < o->oPosZ) {
        return TRUE;
    }
    return FALSE;
}

s32 cur_obj_outside_home_rectangle(f32 minX, f32 maxX, f32 minZ, f32 maxZ) {
    if (o->oHomeX + minX > o->oPosX) {
        return TRUE;
    }
    if (o->oHomeX + maxX < o->oPosX) {
        return TRUE;
    }
    if (o->oHomeZ + minZ > o->oPosZ) {
        return TRUE;
    }
    if (o->oHomeZ + maxZ < o->oPosZ) {
        return TRUE;
    }
    return FALSE;
}

void cur_obj_set_pos_to_home(void) {
    object_platform_motion_reset(o);
    vec3f_copy(&o->oPosVec, &o->oHomeVec);
}

void cur_obj_set_pos_to_home_and_stop(void) {
    cur_obj_set_pos_to_home();

    o->oForwardVel = 0;
    o->oVelY = 0;
}

void cur_obj_shake_y(f32 amount) {
    //! Technically could cause a bit of drift, but not much
    if ((o->oTimer & 0x1) == 0) {
        o->oPosY += amount;
    } else {
        o->oPosY -= amount;
    }
}

void cur_obj_start_cam_event(UNUSED struct Object *obj, s32 cameraEvent) {
    gPlayerCameraState->cameraEvent = (s16) cameraEvent;
    gSecondCameraFocus = o;
}

void obj_set_billboard(struct Object *obj) {
    obj->header.gfx.node.flags |= GRAPH_RENDER_BILLBOARD;
}

void cur_obj_set_hitbox_radius_and_height(f32 radius, f32 height) {
    o->hitboxRadius = radius;
    o->hitboxHeight = height;
}

void cur_obj_set_hurtbox_radius_and_height(f32 radius, f32 height) {
    o->hurtboxRadius = radius;
    o->hurtboxHeight = height;
}

static void obj_spawn_loot_coins(struct Object *obj, s32 numCoins, f32 baseYVel,
                                 const BehaviorScript *coinBehavior, s16 xzJitterWidth,
                                 ModelID16 model) {
    s32 i;
    struct Surface *floor;
    struct Object *coin;

    // Choose one pre-jitter Y for the drop; child X/Z jitter does not query a new floor.
    f32 spawnHeight = find_floor(obj->oPosX, obj->oPosY, obj->oPosZ, &floor);
    if (obj->oPosY - spawnHeight > 100.0f) {
        spawnHeight = obj->oPosY;
    }

    for (i = 0; i < numCoins; i++) {
        if (obj->oNumLootCoins <= 0) {
            break;
        }

        // The owner holds the remaining loot; consume one reward before allocating its child.
        obj->oNumLootCoins--;

        coin = spawn_object(obj, model, coinBehavior);
        obj_translate_xz_gameplay(coin, xzJitterWidth);
        coin->oPosY = spawnHeight;
        // Standard yellow initialization uses this offset; jumping blue has a fixed launch.
        coin->oCoinBaseYVel = baseYVel;
    }
}

void obj_spawn_loot_blue_coins(struct Object *obj, s32 numCoins, f32 baseYVel, s16 xzJitterWidth) {
    if (bowser_arena_try_drop_coin(obj)) {
        return;
    }
    obj_spawn_loot_coins(obj, numCoins, baseYVel, bhvBlueCoinJumping, xzJitterWidth, MODEL_BLUE_COIN);
}

// Emit without checking or consuming stored loot; callers own that accounting.
// Single coins aim at Mario; bundles use equal speeds and evenly spaced angles.
void obj_spawn_coin_ring(struct Object *obj, s32 numCoins, f32 baseYVel) {
    s32 i;
    for (i = 0; i < numCoins; i++) {
        struct Object *coin = spawn_object(obj, MODEL_YELLOW_COIN, bhvSingleCoinGetsSpawned);
        coin->oCoinSpawnConfigured = TRUE;
        coin->oMoveAngleYaw =
            numCoins == 1 ? obj_angle_to_object(coin, gMarioObject) : i * 0x10000 / numCoins;
        coin->oForwardVel = 10.0f;
        coin->oVelY = 30.0f + baseYVel;
    }
}

void obj_spawn_loot_yellow_coins(struct Object *obj, s32 numCoins, f32 baseYVel) {
    if (bowser_arena_try_drop_coin(obj)) {
        return;
    }
    if (numCoins > obj->oNumLootCoins) {
        numCoins = obj->oNumLootCoins;
    }
    if (numCoins <= 0) {
        return;
    }

    // Multi-coin rewards burst in a ring; single enemy coins still aim at Mario.
    if (numCoins > 1 || obj_has_behavior(obj, bhvBreakableBox)) {
        obj_spawn_coin_ring(obj, numCoins, baseYVel);
        obj->oNumLootCoins -= numCoins;
    } else {
        obj_spawn_loot_coins(obj, numCoins, baseYVel, bhvSingleCoinGetsSpawned, 0, MODEL_YELLOW_COIN);
    }
}

void cur_obj_spawn_loot_coin_at_mario_pos(void) {
    if (bowser_arena_try_drop_coin(o)) {
        return;
    }
    if (o->oNumLootCoins <= 0) {
        return;
    }

    o->oNumLootCoins--;

    struct Object *coin = spawn_object(o, MODEL_YELLOW_COIN, bhvSingleCoinGetsSpawned);
    // Launch settings remain owned by the standard initializer; this path is not configured.
    coin->oVelY = 30.0f;

    obj_copy_pos(coin, gMarioObject);
}

UNUSED f32 cur_obj_abs_y_dist_to_home(void) {
    return absf(o->oHomeY - o->oPosY);
}

UNUSED s32 cur_obj_advance_looping_anim(void) {
    s32 animFrame = o->header.gfx.animInfo.animFrame;
    s32 loopEnd = o->header.gfx.animInfo.curAnim->loopEnd;

    if (animFrame < 0) {
        animFrame = 0;
    } else if (loopEnd - 1 == animFrame) {
        animFrame = 0;
    } else {
        animFrame++;
    }

    return (animFrame << 16) / loopEnd;
}

static ALWAYS_INLINE s32 cur_obj_detect_steep_floor(struct StepFloor *last, s16 steepAngleDegrees) {
    struct Surface *intendedFloor;
    if (o->oForwardVel != 0.0f) {
        f32 intendedX = o->oPosX + o->oVelX;
        f32 intendedZ = o->oPosZ + o->oVelZ;
        f32 intendedFloorHeight = step_find_floor(last, intendedX, o->oPosY, intendedZ, &intendedFloor);
        f32 deltaFloorHeight = intendedFloorHeight - o->oFloorHeight;

        if (intendedFloorHeight < FLOOR_LOWER_LIMIT_MISC) {
            o->oWallAngle = (o->oMoveAngleYaw + 0x8000);
            return TRUE;
        } else if ((intendedFloor->normal.y < coss((s16) (steepAngleDegrees * (0x10000 / 360))))
                   && (deltaFloorHeight > 0) && (intendedFloorHeight > o->oPosY)) {
            o->oWallAngle = atan2s(intendedFloor->normal.z, intendedFloor->normal.x);
            return TRUE;
        } else {
            return FALSE;
        }
    }

    return FALSE;
}

s32 cur_obj_resolve_wall_collisions(void) {
    f32 radius = o->oWallHitboxRadius;
    if (radius > 0.1f) {
        struct WallCollisionData collisionData;
        collisionData.offsetY = 10.0f;
        collisionData.radius = radius;
        collisionData.x = (s16) o->oPosX;
        collisionData.y = (s16) o->oPosY;
        collisionData.z = (s16) o->oPosZ;
        s32 numCollisions = find_wall_collisions(&collisionData);
        if (numCollisions != 0) {
            o->oPosX = collisionData.x;
            o->oPosY = collisionData.y;
            o->oPosZ = collisionData.z;
            struct Surface *wall = collisionData.walls[collisionData.numWalls - 1];

            o->oWallAngle = SURFACE_YAW(wall);
            return (abs_angle_diff(o->oWallAngle, o->oMoveAngleYaw) > 0x4000);
        }
    }

    return FALSE;
}

#if COLLISION_RESULT_CACHES
#define INACTIVE_OBJECT_FLOOR_CACHE_SIZE 32

struct InactiveObjectFloorCacheEntry {
    struct Object *object;
    struct Surface *floor;
    Vec3f pos;
    f32 height;
    u32 generation;
    u32 grateFlag;
};

static struct InactiveObjectFloorCacheEntry sInactiveObjectFloorCache[INACTIVE_OBJECT_FLOOR_CACHE_SIZE];

#endif

static void cur_obj_update_floor(void) {
#if COLLISION_RESULT_CACHES
    struct InactiveObjectFloorCacheEntry *entry = NULL;
    u32 grateFlag = o->activeFlags & ACTIVE_FLAG_MOVE_THROUGH_GRATE;
    s32 ordinaryQuery = gCollisionFlags == 0;
    if ((o->activeFlags & (ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM)) && o != gMarioObject
        && !is_outside_level_bounds(o->oPosX, o->oPosZ)
        && surface_query_cell_is_empty(GET_CELL_COORD(o->oPosX), GET_CELL_COORD(o->oPosZ),
                                       SPATIAL_PARTITION_FLOORS, SURFACE_QUERY_DYNAMIC)) {
        u32 slot = ((uintptr_t) o / sizeof(struct Object)) & (INACTIVE_OBJECT_FLOOR_CACHE_SIZE - 1);
        entry = &sInactiveObjectFloorCache[slot];
    }
    // Suspended movement can retain static support, but moving geometry and
    // special queries still need the native search and flag consumption.
    if (entry != NULL && ordinaryQuery && o->oFloor != NULL
        && !(o->oFloor->flags & SURFACE_FLAG_DYNAMIC) && entry->object == o && entry->floor == o->oFloor
        && entry->generation == gStaticSurfaceGeneration && entry->grateFlag == grateFlag
        && entry->height == o->oFloorHeight && entry->pos[0] == o->oPosX && entry->pos[1] == o->oPosY
        && entry->pos[2] == o->oPosZ) {
        o->oFloorType = o->oFloor->type;
        o->oFloorRoom = o->oFloor->room;
        return;
    }
#endif
    struct Surface *floor = cur_obj_update_floor_height_and_get_floor();
    o->oFloor = floor;

#if COLLISION_RESULT_CACHES
    // Active and dynamic-supported objects cannot reuse this entry. Leave
    // unrelated dormant objects' cached support intact instead of evicting it.
    if (entry != NULL && ordinaryQuery && floor != NULL && !(floor->flags & SURFACE_FLAG_DYNAMIC)) {
        entry->object = o;
        entry->floor = floor;
        vec3f_copy(entry->pos, &o->oPosVec);
        entry->height = o->oFloorHeight;
        entry->generation = gStaticSurfaceGeneration;
        entry->grateFlag = grateFlag;
    } else if (entry != NULL && entry->object == o) {
        // A special query cannot seed support for the next ordinary query.
        entry->object = NULL;
    }

#endif

    if (floor != NULL) {
        SurfaceType floorType = floor->type;
        o->oFloorType = floorType;
        o->oFloorRoom = floor->room;
    } else {
        o->oFloorType = SURFACE_DEFAULT;
        o->oFloorRoom = 0;
    }
}

static ALWAYS_INLINE void cur_obj_update_floor_and_resolve_wall_collisions(struct StepFloor *last,
                                                                           s16 steepSlopeDegrees) {
    if (o->activeFlags & (ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM)) {
        cur_obj_update_floor();
        o->oMoveFlags &= ~(OBJ_MOVE_HIT_WALL | OBJ_MOVE_MASK_IN_WATER);

        if (o->oPosY > o->oFloorHeight) {
            o->oMoveFlags |= OBJ_MOVE_IN_AIR;
        }
    } else {
        o->oMoveFlags &= ~OBJ_MOVE_HIT_WALL;
        if (cur_obj_resolve_wall_collisions()) {
            o->oMoveFlags |= OBJ_MOVE_HIT_WALL;
        }

        cur_obj_update_floor();

        if (o->oPosY > o->oFloorHeight) {
            o->oMoveFlags |= OBJ_MOVE_IN_AIR;
        }

        if (last != NULL) {
            last->x = o->oPosX;
            last->y = o->oPosY;
            last->z = o->oPosZ;
            last->height = o->oFloorHeight;
            last->floor = o->oFloor;
        }
        if (cur_obj_detect_steep_floor(last, steepSlopeDegrees)) {
            o->oMoveFlags |= OBJ_MOVE_HIT_WALL;
        }
    }
}

void cur_obj_update_floor_and_walls(void) {
    cur_obj_update_floor_and_resolve_wall_collisions(NULL, 60);
}

// Sweep external object travel before endpoint queries can hide a crossed thin surface.
// A platform's support floor must not block the motion it supplies to its rider.
static u32 sweep_object_motion(struct Object *obj, Vec3f start, Vec3f target,
                               struct Object *supportObject, f32 wallRadius) {
    struct MovingBodyProfile profile = { MAX(10.0f, obj->hitboxHeight),
                                         { 10.0f, 10.0f },
                                         { wallRadius, wallRadius } };
    Vec3f position, remaining;
    u32 contacts = 0;
    vec3f_copy(position, start);
    vec3f_diff(remaining, target, start);
    for (s32 slide = 0; slide < 4; slide++) {
        // Surfaces can appear in several cells. Remember only this slide's
        // tested surfaces; saturation falls back to testing, never omission.
        struct Surface *tested[32];
        s32 testedCount = 0;
        f32 earliest = 1.0f;
        Vec3f normal = { 0 }, next, sweepMin, sweepMax;
        s32 found = FALSE, uncertain = FALSE;
        vec3f_sum(next, position, remaining);
        f32 radius = wallRadius + 1.0f;
        for (s32 axis = 0; axis < 3; axis++) {
            sweepMin[axis] = MIN(position[axis], next[axis]) - (axis == 1 ? 1.0f : radius);
            sweepMax[axis] =
                MAX(position[axis], next[axis]) + (axis == 1 ? profile.height + 1.0f : radius);
        }
        s32 lowX = MAX(0, (s32) (MIN(position[0], next[0]) - radius + LEVEL_BOUNDARY_MAX) / CELL_SIZE);
        s32 highX = MIN(NUM_CELLS - 1,
                        (s32) (MAX(position[0], next[0]) + radius + LEVEL_BOUNDARY_MAX) / CELL_SIZE);
        s32 lowZ = MAX(0, (s32) (MIN(position[2], next[2]) - radius + LEVEL_BOUNDARY_MAX) / CELL_SIZE);
        s32 highZ = MIN(NUM_CELLS - 1,
                        (s32) (MAX(position[2], next[2]) + radius + LEVEL_BOUNDARY_MAX) / CELL_SIZE);
        for (s32 z = lowZ; z <= highZ; z++) {
            for (s32 x = lowX; x <= highX; x++) {
                for (s32 kind = 0; kind < SPATIAL_PARTITION_WATER; kind++) {
                    for (s32 dynamic = 0; dynamic < 2; dynamic++) {
                        struct SurfaceQueryIterator candidates = surface_query_cell(
                            x, z, kind, dynamic ? SURFACE_QUERY_DYNAMIC : SURFACE_QUERY_STATIC);
                        struct Surface *s;
                        while ((s = surface_query_next(&candidates)) != NULL) {
#if COLLISION_PROFILING
                            COLLISION_PROFILE_COUNT(COLLISION_PROFILE_OBJECT_SWEEP_NODES);
#endif
                            if (s->object == obj
                                || (supportObject != NULL && s->object == supportObject
                                    && kind == SPATIAL_PARTITION_FLOORS)
                                || s->type == SURFACE_INTANGIBLE || s->type == SURFACE_CAMERA_BOUNDARY
                                || (s->type == SURFACE_VANISH_CAP_WALLS
                                    && (obj->activeFlags & ACTIVE_FLAG_MOVE_THROUGH_GRATE))) {
                                continue;
                            }
                            if (s->upperY < sweepMin[1] || s->lowerY > sweepMax[1]) {
                                continue;
                            }
                            // A partition cell is much wider than the enemy's travel.
                            // Reject separated triangle bounds before convex casts.
                            if (MAX(s->vertex1[0], MAX(s->vertex2[0], s->vertex3[0])) < sweepMin[0]
                                || MIN(s->vertex1[0], MIN(s->vertex2[0], s->vertex3[0])) > sweepMax[0]
                                || MAX(s->vertex1[2], MAX(s->vertex2[2], s->vertex3[2])) < sweepMin[2]
                                || MIN(s->vertex1[2], MIN(s->vertex2[2], s->vertex3[2]))
                                       > sweepMax[2]) {
                                continue;
                            }
                            // Ground/ceiling use the native feet/head endpoints;
                            // horizontal clearance belongs to the wall probe only.
                            struct MovingBodyProfile probe = profile;
                            if (kind != SPATIAL_PARTITION_WALLS) {
                                probe.diskRadius[1] = 0.0f;
                                probe.diskRadius[0] = 0.0f;
                            }
                            Vec3f opposite = { -s->normal.x, -s->normal.y, -s->normal.z }, supportPoint;
                            f32 fromPlane = s->normal.x * position[0] + s->normal.y * position[1]
                                            + s->normal.z * position[2] + s->originOffset;
                            f32 toPlane = s->normal.x * next[0] + s->normal.y * next[1]
                                          + s->normal.z * next[2] + s->originOffset;
                            // For fixed terrain and linear travel, the minimum plane
                            // gap is at an endpoint. Keep a margin larger than cast skin.
                            if (MIN(fromPlane, toPlane)
                                    - moving_body_support(&probe, opposite, supportPoint)
                                > 1.0f) {
                                continue;
                            }
                            s32 duplicate = FALSE;
                            for (s32 i = 0; i < testedCount; i++) {
                                if (tested[i] == s) {
                                    duplicate = TRUE;
                                    break;
                                }
                            }
                            if (duplicate) {
                                continue;
                            }
                            if (testedCount < (s32) ARRAY_COUNT(tested)) {
                                tested[testedCount++] = s;
                            }
                            Vec3f vertices[3], hitNormal;
                            vec3s_to_vec3f(vertices[0], s->vertex1);
                            vec3s_to_vec3f(vertices[1], s->vertex2);
                            vec3s_to_vec3f(vertices[2], s->vertex3);
                            f32 fraction;
                            s32 hit = moving_triangle_cast(&probe, position, next, vertices, vertices,
                                                           &fraction, hitNormal);
                            if (hit == MOVING_CAST_INDETERMINATE) {
                                uncertain = TRUE;
                            }
                            // A resting/overlapping contact must allow tangential and
                            // separating travel. Otherwise four zero-time hits consume
                            // every slide, preventing gravity from ever landing us.
                            if (hit == MOVING_CAST_HIT && fraction == 0.0f
                                && vec3f_dot(hitNormal, remaining) >= -0.00001f) {
                                continue;
                            }
                            if (hit == MOVING_CAST_HIT && fraction < earliest) {
                                earliest = fraction;
                                found = TRUE;
                                vec3f_copy(normal, hitNormal);
                            }
                        }
                    }
                }
            }
        }
        if (uncertain) {
            break; // Keep the last reached position, without damage.
        }
        if (!found) {
            vec3f_copy(position, next);
            break;
        }
        for (s32 axis = 0; axis < 3; axis++) {
            position[axis] += earliest * remaining[axis] + normal[axis] * 0.02f;
            remaining[axis] *= 1.0f - earliest;
        }
        f32 into = vec3f_dot(normal, remaining);
        if (into < 0.0f) {
            for (s32 axis = 0; axis < 3; axis++) {
                remaining[axis] -= into * normal[axis];
            }
        }
        if (normal[1] > 0.01f) {
            contacts |= OBJ_MOVE_LANDED;
        } else if (normal[1] < -0.01f) {
            contacts |= OBJ_MOVE_HIT_EDGE;
        } else {
            contacts |= OBJ_MOVE_HIT_WALL;
        }
    }
    vec3f_copy(target, position);
    return contacts;
}

u32 object_resolve_platform_motion(struct Object *obj, Vec3f start, Vec3f target,
                                   struct Object *support) {
    f32 radius = MAX(obj->oWallHitboxRadius, MIN(obj->hitboxRadius, 90.0f));
    return sweep_object_motion(obj, start, target, support, radius);
}

void cur_obj_move_stunned(void) {
    if (o->activeFlags & (ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM)) {
        return;
    }
    Vec3f start, target;
    vec3f_copy(start, &o->oPosVec);
    cur_obj_compute_vel_xz();
    cur_obj_apply_drag_xz(o->oDragStrength);
    if ((o->oMoveFlags & OBJ_MOVE_AT_WATER_SURFACE) && o->oVelY > 5.0f) {
        o->oMoveFlags &= ~OBJ_MOVE_MASK_IN_WATER;
        o->oMoveFlags |= OBJ_MOVE_LEAVING_WATER;
    }
    s32 inWater = (o->oMoveFlags & OBJ_MOVE_MASK_IN_WATER) != 0;
    f32 buoyancy = (o->oMoveFlags & OBJ_MOVE_MASK_IN_WATER) ? o->oBuoyancy : 0.0f;
    object_platform_motion_before_step(o);
    o->oVelY = MAX(-78.0f, o->oVelY + o->oGravity + buoyancy);
    vec3f_set(target, start[0] + o->oVelX, start[1] + o->oVelY, start[2] + o->oVelZ);
    u32 contacts = sweep_object_motion(o, start, target, NULL, o->oWallHitboxRadius);
    vec3f_copy(&o->oPosVec, target);
    cur_obj_update_floor();
    o->oMoveFlags &= ~OBJ_MOVE_LEFT_GROUND;
    f32 water = (o->activeFlags & ACTIVE_FLAG_IGNORE_ENV_BOXES) ? FLOOR_LOWER_LIMIT
                                                                : find_water_level(o->oPosX, o->oPosZ);
    // Native flags/bounce update once, against the accepted floor rather than
    // the floor at the beginning of the frame. Water entry also respects it.
    if ((contacts & OBJ_MOVE_LANDED) && o->oVelY <= 0.0f && o->oFloor != NULL
        && absf(o->oPosY - o->oFloorHeight) < 0.1f) {
        o->oPosY = o->oFloorHeight - 0.01f;
    }
    // Receding water cannot pull the accepted position through a dry floor.
    if ((!inWater && o->oPosY > water) || (contacts & OBJ_MOVE_LANDED)
        || (o->oFloor != NULL && water < o->oFloorHeight)) {
        cur_obj_move_update_ground_air_flags(o->oGravity, o->oBounciness);
        if (o->oPosY <= water) {
            o->oMoveFlags &= ~OBJ_MOVE_MASK_ON_GROUND;
            o->oMoveFlags |= OBJ_MOVE_UNDERWATER_ON_GROUND;
        }
    } else if (!inWater) {
        o->oMoveFlags |= OBJ_MOVE_ENTERED_WATER;
        o->oMoveFlags &= ~OBJ_MOVE_MASK_ON_GROUND;
    } else if (o->oPosY < water) {
        o->oMoveFlags &= ~OBJ_MOVE_ENTERED_WATER;
        cur_obj_move_update_underwater_flags();
    } else {
        o->oPosY = water;
        o->oVelY = 0.0f;
        o->oMoveFlags &=
            ~(OBJ_MOVE_UNDERWATER_OFF_GROUND | OBJ_MOVE_UNDERWATER_ON_GROUND | OBJ_MOVE_ENTERED_WATER);
        o->oMoveFlags |= OBJ_MOVE_AT_WATER_SURFACE;
    }
    if ((contacts & OBJ_MOVE_HIT_EDGE) && o->oVelY > 0.0f) {
        o->oVelY = 0.0f;
    }
    if (contacts & OBJ_MOVE_HIT_WALL) {
        o->oVelZ = 0.0f;
        o->oVelX = 0.0f;
    }
    o->oMoveFlags |= contacts & OBJ_MOVE_HIT_WALL;
    COND_BIT(
        !(o->oMoveFlags
          & (OBJ_MOVE_MASK_ON_GROUND | OBJ_MOVE_AT_WATER_SURFACE | OBJ_MOVE_UNDERWATER_OFF_GROUND)),
        o->oMoveFlags, OBJ_MOVE_IN_AIR);
    o->oForwardVel = sqrtf(sqr(o->oVelX) + sqr(o->oVelZ));
}

static ALWAYS_INLINE void move_standard_step(struct StepFloor *last, s16 steepSlopeAngleDegrees) {
    f32 gravity = o->oGravity;
    f32 bounciness = o->oBounciness;
    f32 buoyancy = o->oBuoyancy;
    f32 dragStrength = o->oDragStrength;
    f32 steepSlopeNormalY;
    s32 careAboutEdgesAndSteepSlopes = FALSE;
    s32 negativeSpeed = FALSE;

    //! Because some objects allow these active flags to be set but don't
    //  avoid updating when they are, we end up with "partial" updates, where
    //  an object's internal state will be updated, but it doesn't move.
    //  This allows numerous glitches and is typically referred to as
    //  deactivation (though this term has a different meaning in the code).
    //  Objects that do this will be marked with //PARTIAL_UPDATE.
    if (!(o->activeFlags & (ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM))) {
        if (steepSlopeAngleDegrees < 0) {
            careAboutEdgesAndSteepSlopes = TRUE;
            steepSlopeAngleDegrees = -steepSlopeAngleDegrees;
        }
        // Optimize for the most commonly used values
        if (steepSlopeAngleDegrees == 78) {
            steepSlopeNormalY = COS78;
        } else if (steepSlopeAngleDegrees == -78) {
            steepSlopeNormalY = -COS78;
        } else {
            steepSlopeNormalY = coss(DEGREES(steepSlopeAngleDegrees));
        }

        cur_obj_compute_vel_xz();
        cur_obj_apply_drag_xz(dragStrength);

        cur_obj_move_xz(last, steepSlopeNormalY, careAboutEdgesAndSteepSlopes);
        cur_obj_move_y(gravity, bounciness, buoyancy);

        if (o->oForwardVel < 0.0f) {
            negativeSpeed = TRUE;
        }
        o->oForwardVel = sqrtf(sqr(o->oVelX) + sqr(o->oVelZ));
        if (negativeSpeed == TRUE) {
            o->oForwardVel = -o->oForwardVel;
        }
    }
}

void cur_obj_move_standard(s16 steepSlopeAngleDegrees) {
    move_standard_step(NULL, steepSlopeAngleDegrees);
}

// Share a floor result only within one uninterrupted movement step. A special
// query can consume its flags before the next probe, so keep both lookups then.
static ALWAYS_INLINE void update_floor_and_move(s16 steepSlopeAngleDegrees, s32 bounce) {
    struct StepFloor last;
    struct StepFloor *step = NULL;
    if (gCollisionFlags == 0 && o != gMarioObject
        && !(o->activeFlags & (ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM))) {
        step = &last;
    }
    cur_obj_update_floor_and_resolve_wall_collisions(step, 60);
    if (bounce) {
        cur_obj_if_hit_wall_bounce_away();
    }
    move_standard_step(step, steepSlopeAngleDegrees);
}

void cur_obj_update_floor_and_move_standard(s16 steepSlopeAngleDegrees) {
    update_floor_and_move(steepSlopeAngleDegrees, FALSE);
}

// The WDW basin, tower and raised deck have flat, open interiors. Only reuse a
// static floor while both horizontal probes stay on the same flat platform.
// Require strict triangle containment at the current point to preserve tie order.
static s32 wdw_coin_inside_floor(const struct Surface *floor, s32 x, s32 z) {
    const TerrainData *v = floor->vertex1;
    const TerrainData *w = floor->vertex2;
    const TerrainData *u = floor->vertex3;
    return (v[2] - z) * (w[0] - v[0]) > (v[0] - x) * (w[2] - v[2])
           && (w[2] - z) * (u[0] - w[0]) > (w[0] - x) * (u[2] - w[2])
           && (u[2] - z) * (v[0] - u[0]) > (u[0] - x) * (v[2] - u[2]);
}

// A face projection and its edge margin can each reach one wall radius.
// Use 64 units for radius 30, including integer truncation and edge padding.
static s32 coin_surface_overlaps(const struct Surface *surface, s32 x, s32 z, s32 radius) {
    s32 lowX = MIN(surface->vertex1[0], MIN(surface->vertex2[0], surface->vertex3[0]));
    s32 highX = MAX(surface->vertex1[0], MAX(surface->vertex2[0], surface->vertex3[0]));
    s32 lowZ = MIN(surface->vertex1[2], MIN(surface->vertex2[2], surface->vertex3[2]));
    s32 highZ = MAX(surface->vertex1[2], MAX(surface->vertex2[2], surface->vertex3[2]));
    return x + radius >= lowX && x - radius <= highX && z + radius >= lowZ && z - radius <= highZ;
}

static s32 coin_dynamic_cell_is_clear(s32 cellX, s32 cellZ, s32 x, s32 z, s32 radius, s32 lowY,
                                      s32 highY, f32 floorHeight) {
    struct SurfaceNode **cell = gDynamicSurfacePartition[cellZ][cellX];
    for (struct SurfaceNode *node = cell[SPATIAL_PARTITION_WALLS]; node != NULL; node = node->next) {
        const struct Surface *surface = node->surface;
        if (highY + 10 >= surface->lowerY && lowY + 10 <= surface->upperY
            && coin_surface_overlaps(surface, x, z, radius + 64)) {
            return FALSE;
        }
    }
    for (struct SurfaceNode *node = cell[SPATIAL_PARTITION_FLOORS]; node != NULL; node = node->next) {
        const struct Surface *surface = node->surface;
        // Keep equal-height candidates: the dynamic partition wins static ties.
        if (surface->upperY >= floorHeight && surface->lowerY <= highY + FIND_FLOOR_BUFFER
            && coin_surface_overlaps(surface, x, z, radius + 12)) {
            return FALSE;
        }
    }
    return TRUE;
}

struct CoinClearance {
    u32 frame, generation;
    s32 cellX, cellZ, x, z, lowY, highY;
    f32 floorHeight;
    s32 clear;
};

static s32 coin_dynamic_cell_is_empty(s32 cellX, s32 cellZ);

// Only the uninterrupted coin loop can share collision results. Other behaviors
// may replace dynamic surfaces in place, even within a frame.
u32 gCoinClearanceBatch;

static s32 coin_dynamic_clearance(s32 cellX, s32 cellZ, s32 x, s32 y, s32 z) {
    if (coin_dynamic_cell_is_empty(cellX, cellZ)) {
        return TRUE;
    }

    static struct CoinClearance entries[4];
    struct CoinClearance *entry = &entries[(cellX & 1) + 2 * (cellZ & 1)];
    const s32 radius = 128;
    if (!gCoinClearanceBatch) {
        return coin_dynamic_cell_is_clear(cellX, cellZ, x, z, 0, y, y, o->oFloorHeight);
    }
    if (entry->frame != gGlobalTimer || entry->generation != gCoinClearanceBatch
        || entry->cellX != cellX || entry->cellZ != cellZ || absi(x - entry->x) > radius
        || absi(z - entry->z) > radius || y < entry->lowY || y > entry->highY
        || o->oFloorHeight < entry->floorHeight) {
        entry->frame = gGlobalTimer;
        entry->cellX = cellX;
        entry->cellZ = cellZ;
        entry->x = x;
        entry->z = z;
        entry->lowY = y - 32;
        entry->highY = y + 32;
        entry->floorHeight = o->oFloorHeight;
        entry->clear = coin_dynamic_cell_is_clear(cellX, cellZ, x, z, radius, entry->lowY, entry->highY,
                                                  entry->floorHeight);
        entry->generation = gCoinClearanceBatch;
    }
    return entry->clear || coin_dynamic_cell_is_clear(cellX, cellZ, x, z, 0, y, y, o->oFloorHeight);
}

static s32 wdw_coin_clear_path(void) {
    struct Surface *floor = o->oFloor;
    if (floor == NULL || (floor->flags & SURFACE_FLAG_DYNAMIC) || floor->room != 0
        || gCollisionFlags != 0 || o->oWallHitboxRadius != 30 || o->oDragStrength != 10.0f
        || o->oForwardVel < 0.0f || o->oForwardVel > 10.0f || absf(o->oVelX) > 10.0f
        || absf(o->oVelZ) > 10.0f
        || (o->activeFlags & (ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM))) {
        return FALSE;
    }

    s32 x = (s32) o->oPosX;
    s32 z = (s32) o->oPosZ;
    f32 y = o->oPosY;
    // Leave room for truncation, the 30-unit wall radius and both 10-unit
    // motion probes. Walls ending at floor height are below the +10 wall probe.
    if (o->oFloorHeight == 0.0f && x >= -3806 && x <= -3100 && z >= 3430 && z <= 4575 && y >= -20.0f
        && y <= 900.0f) {
        // The entire rectangle lies strictly inside the basin's northwest triangle.
    } else if (o->oFloorHeight == 3584.0f && x >= 551 && x <= 1267 && z >= -2264 && z <= -1190
               && y >= 3584.0f && y <= 4100.0f) {
        if (!wdw_coin_inside_floor(floor, x, z)) {
            return FALSE;
        }
    } else if (o->oFloorHeight == 2816.0f && x >= -2177 && x <= -1917 && z >= -631 && z <= -345
               && y >= 2816.0f && y <= 3300.0f) {
        // The 12-unit expanded rectangle is covered by the flat pentagonal top.
        // Retain the original floor pointer and strict triangle tie behavior.
        if (!wdw_coin_inside_floor(floor, x, z)) {
            return FALSE;
        }
    } else if (o->oFloorHeight == 2304.0f && x >= -2750 && x <= -1430 && z >= -1180 && z <= -524
               && y >= 2304.0f && y <= 3300.0f) {
        // Exclude the pentagonal plinth and its raised sides.
        if ((x >= -2305 && x <= -1789 && z >= -781) || !wdw_coin_inside_floor(floor, x, z)) {
            return FALSE;
        }
    } else {
        return FALSE;
    }

    for (s32 j = GET_CELL_COORD(z - 32); j <= GET_CELL_COORD(z + 32); j++) {
        for (s32 i = GET_CELL_COORD(x - 32); i <= GET_CELL_COORD(x + 32); i++) {
            if (!coin_dynamic_clearance(i, j, x, (s32) y, z)) {
                return FALSE;
            }
        }
    }
    return TRUE;
}

// The old velocity and the dragged launch vector each move at most 10 units per axis.
// Test the worst corner of a 12-unit box against each edge to include float truncation.
static s32 coin_inside_edge(const TerrainData *v, const TerrainData *w, s32 x, s32 z) {
    s32 dx = w[0] - v[0];
    s32 dz = w[2] - v[2];
    s64 side = (s64) (v[2] - z) * dx - (s64) (v[0] - x) * dz;
    return side > 12 * (absi(dx) + absi(dz));
}

// Dynamic cells are shared by every eligible coin probe. The surface loader
// clears this bit whenever a dynamic wall or floor is inserted or removed.
static s32 coin_dynamic_cell_is_empty(s32 cellX, s32 cellZ) {
#if ROCKING_SHIP_LAZY_COLLISION
    // A ship surface may still be queued for insertion into this cell.
    prepare_rocking_ship_cell(cellX, cellZ);
#endif
    if (!gEmptyDynamicWallFloorCells[cellZ][cellX]) {
        struct SurfaceNode **cell = gDynamicSurfacePartition[cellZ][cellX];
        if (cell[SPATIAL_PARTITION_WALLS] != NULL || cell[SPATIAL_PARTITION_FLOORS] != NULL) {
            return FALSE;
        }
        gEmptyDynamicWallFloorCells[cellZ][cellX] = TRUE;
    }
    return TRUE;
}

// Prove that all three floor probes have the same winner without relying on a
// particular area's layout. Leave edges, room changes and stacked terrain to the solver.
// Keep the full grid walk out of the bouncing coin movement loop.
static __attribute__((noinline)) s32 coin_has_clear_cell(void) {
    if (o->oFloor == NULL || gCollisionFlags != 0 || o->oWallHitboxRadius != 30.0f
        || o->oDragStrength != 10.0f || o->oForwardVel < 0.0f || o->oForwardVel > 10.0f
        || absf(o->oVelX) > 10.0f || absf(o->oVelZ) > 10.0f
        || (o->activeFlags & (ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM))) {
        return FALSE;
    }

    s32 x = o->oPosX;
    s32 z = o->oPosZ;
    s32 cellX = GET_CELL_COORD(x);
    s32 cellZ = GET_CELL_COORD(z);
    if (is_outside_level_bounds(x - 30, z - 30) || is_outside_level_bounds(x + 30, z + 30)
        || GET_CELL_COORD(x - 30) != GET_CELL_COORD(x + 30)
        || GET_CELL_COORD(z - 30) != GET_CELL_COORD(z + 30)
        || !surface_query_cell_is_empty(cellX, cellZ, SPATIAL_PARTITION_WALLS, SURFACE_QUERY_STATIC)) {
        return FALSE;
    }

    // Obtain the first live candidate before reading any cached support fields.
    // It wins all equal-height ties. Fixed-height floors exclude signed zero.
    struct SurfaceQueryIterator floors =
        surface_query_cell(cellX, cellZ, SPATIAL_PARTITION_FLOORS, SURFACE_QUERY_STATIC);
    struct Surface *floor = surface_query_next(&floors);
    f32 height = o->oFloorHeight;
    if (floor != o->oFloor || !(floor->flags & SURFACE_FLAG_FIXED_HEIGHT)
        || height != -floor->originOffset || height < FLOOR_LOWER_LIMIT_MISC
        || (s32) o->oPosY + FIND_FLOOR_BUFFER < height || floor->room != 0 || o->oFloorRoom != 0
        || floor->type != o->oFloorType || floor->type == SURFACE_INTANGIBLE
        || floor->type == SURFACE_CAMERA_BOUNDARY || floor->type == SURFACE_VANISH_CAP_WALLS
        || floor->type == SURFACE_MARIO_ONLY_GRIPPY) {
        return FALSE;
    }
    struct Surface *next;
    while ((next = surface_query_next(&floors)) != NULL && next->upperY >= height) {
        if (!(next->flags & SURFACE_FLAG_FIXED_HEIGHT) || -next->originOffset > height) {
            return FALSE;
        }
    }
    return coin_inside_edge(floor->vertex1, floor->vertex2, x, z)
           && coin_inside_edge(floor->vertex2, floor->vertex3, x, z)
           && coin_inside_edge(floor->vertex3, floor->vertex1, x, z)
           && coin_dynamic_clearance(cellX, cellZ, x, (s32) o->oPosY, z);
}

// Both open-path checks validate drag strength 10.
// Keep the float square and deceleration rounding used by the shared mover.
static f32 coin_drag_component(f32 value) {
    if (value != 0.0f) {
        f32 decel = sqr(value) * (10.0f * 0.0001L);
        if (value > 0.0f) {
            value -= decel;
            if (value < 0.001f) {
                value = 0.0f;
            }
        } else {
            value += decel;
            if (value > -0.001f) {
                value = 0.0f;
            }
        }
    }
    return value;
}

static void coin_compute_dragged_velocity(void) {
    // GCC's production -fno-signed-zeros can drop the native -0.0 cosine.
    cur_obj_compute_vel_xz();
    if (((u16) o->oMoveAngleYaw & 0x3FFF) == 0) {
        cur_obj_apply_drag_xz(o->oDragStrength);
        return;
    }
    f32 x = o->oVelX;
    f32 z = o->oVelZ;
    if (x != 0.0f && z == -x) {
        x = coin_drag_component(x);
        z = (x == 0.0f) ? 0.0f : -x;
    } else if (x != 0.0f && x == z) {
        x = coin_drag_component(x);
        z = x;
    } else {
        x = coin_drag_component(x);
        z = coin_drag_component(z);
    }
    o->oVelX = x;
    o->oVelZ = z;
}

static f32 coin_horizontal_speed(void) {
    f32 x = o->oVelX;
    f32 z = o->oVelZ;
    // Over this normal finite range, correctly rounded sqrt(x*x) equals |x|.
    // Keep the shared expression for tiny values, infinities and NaNs.
    if (z == 0.0f && absf(x) >= 0.001f && absf(x) <= 10.0f) {
        return absf(x);
    }
    if (x == 0.0f && absf(z) >= 0.001f && absf(z) <= 10.0f) {
        return absf(z);
    }
    return sqrtf(sqr(x) + sqr(z));
}

struct CoinVerticalMotion {
    u32 frame, batch, flags;
    u32 y, velocity, floorHeight, gravity, bounce;
    s32 floorType;
    f32 movedY, movedVelocity, resultY, resultVelocity;
    u32 resultFlags;
};

static u32 coin_vertical_bits(f32 value) {
    union {
        f32 value;
        u32 bits;
    } representation = { value };
    return representation.bits;
}

// Share only the dry arithmetic. Each coin keeps its rider hook and live water
// query, including coins that enter raised water or inherit a platform launch.
static void coin_move_shared_vertical(void) {
    static struct CoinVerticalMotion entry;
    if (gCurrLevelNum != LEVEL_WDW || gCurrAreaIndex != 1 || !o->oCoinSpawnConfigured
        || o->oPosY < 2304.0f || o->platform != NULL || !gCoinClearanceBatch
        || (o->oMoveFlags & OBJ_MOVE_MASK_IN_WATER)) {
        cur_obj_move_y(o->oGravity, o->oBounciness, o->oBuoyancy);
        return;
    }

    object_platform_motion_before_step(o);
    s32 matches = entry.frame == gGlobalTimer && entry.batch == gCoinClearanceBatch
                  && entry.flags == o->oMoveFlags && entry.y == coin_vertical_bits(o->oPosY)
                  && entry.velocity == coin_vertical_bits(o->oVelY)
                  && entry.floorHeight == coin_vertical_bits(o->oFloorHeight)
                  && entry.floorType == o->oFloorType
                  && entry.gravity == coin_vertical_bits(o->oGravity)
                  && entry.bounce == coin_vertical_bits(o->oBounciness);
    if (!matches) {
        entry.frame = gGlobalTimer;
        entry.flags = o->oMoveFlags;
        entry.y = coin_vertical_bits(o->oPosY);
        entry.velocity = coin_vertical_bits(o->oVelY);
        entry.floorHeight = coin_vertical_bits(o->oFloorHeight);
        entry.floorType = o->oFloorType;
        entry.gravity = coin_vertical_bits(o->oGravity);
        entry.bounce = coin_vertical_bits(o->oBounciness);
        entry.batch = 0;
    }

    o->oMoveFlags &= ~OBJ_MOVE_LEFT_GROUND;
    f32 waterLevel;
    if (matches) {
        o->oPosY = entry.movedY;
        o->oVelY = entry.movedVelocity;
        waterLevel = (o->activeFlags & ACTIVE_FLAG_IGNORE_ENV_BOXES)
                         ? FLOOR_LOWER_LIMIT
                         : find_water_level(o->oPosX, o->oPosZ);
    } else {
        waterLevel = cur_obj_move_y_and_get_water_level(o->oGravity, 0.0f);
        entry.movedY = o->oPosY;
        entry.movedVelocity = o->oVelY;
    }
    if (o->oPosY > waterLevel) {
        if (matches) {
            o->oPosY = entry.resultY;
            o->oVelY = entry.resultVelocity;
            o->oMoveFlags = entry.resultFlags;
            return;
        }
        cur_obj_move_update_ground_air_flags(o->oGravity, o->oBounciness);
    } else {
        o->oMoveFlags |= OBJ_MOVE_ENTERED_WATER;
        o->oMoveFlags &= ~OBJ_MOVE_MASK_ON_GROUND;
    }
    COND_BIT(
        (!(o->oMoveFlags
           & (OBJ_MOVE_MASK_ON_GROUND | OBJ_MOVE_AT_WATER_SURFACE | OBJ_MOVE_UNDERWATER_OFF_GROUND))),
        o->oMoveFlags, OBJ_MOVE_IN_AIR);
    if (!(o->oMoveFlags & OBJ_MOVE_MASK_IN_WATER)) {
        entry.resultY = o->oPosY;
        entry.resultVelocity = o->oVelY;
        entry.resultFlags = o->oMoveFlags;
        entry.batch = gCoinClearanceBatch;
    }
}

__attribute__((optimize("Os,no-unroll-loops,no-peel-loops"))) void cur_obj_move_bouncing_coin(void) {
    struct Object *const coin = gCurrentObject;
    // Configured WDW rings use their preverified zones instead of a second grid walk.
    s32 useZones = gCurrLevelNum == LEVEL_WDW && gCurrAreaIndex == 1 && coin->oCoinSpawnConfigured;
    if (useZones ? wdw_coin_clear_path() : coin_has_clear_cell()) {
        coin->oMoveFlags &= ~(OBJ_MOVE_HIT_WALL | OBJ_MOVE_HIT_EDGE);
        if (coin->oPosY > coin->oFloorHeight) {
            coin->oMoveFlags |= OBJ_MOVE_IN_AIR;
        }
        coin_compute_dragged_velocity();
        coin->oPosX += coin->oVelX;
        coin->oPosZ += coin->oVelZ;
        coin_move_shared_vertical();
        coin->oForwardVel = coin_horizontal_speed();
        return;
    }
    update_floor_and_move(-62, TRUE);
}

UNUSED static s32 cur_obj_within_bounds(f32 bounds) {
    if (o->oPosX < -bounds || bounds < o->oPosX) {
        return FALSE;
    }
    if (o->oPosY < -bounds || bounds < o->oPosY) {
        return FALSE;
    }
    if (o->oPosZ < -bounds || bounds < o->oPosZ) {
        return FALSE;
    }
    return TRUE;
}

void cur_obj_move_using_vel_and_gravity(void) {
    object_platform_motion_before_step(o);
    o->oVelY += o->oGravity; //! No terminal velocity
    vec3f_add(&o->oPosVec, &o->oVelVec);
}

void cur_obj_move_using_fvel_and_gravity(void) {
    if (o->oDebrisFixedVelocity && o->behavior == segmented_to_virtual(bhvBreakBoxTriangle)) {
        cur_obj_move_using_vel_and_gravity();
        return;
    }
    cur_obj_compute_vel_xz();
    cur_obj_move_using_vel_and_gravity(); //! No terminal velocity
}

void obj_set_pos_relative(struct Object *obj, struct Object *other, f32 dleft, f32 dy, f32 dforward) {
    f32 facingZ = coss(other->oMoveAngleYaw);
    f32 facingX = sins(other->oMoveAngleYaw);

    f32 dz = dforward * facingZ - dleft * facingX;
    f32 dx = dforward * facingX + dleft * facingZ;

    obj->oMoveAngleYaw = other->oMoveAngleYaw;

    obj->oPosX = other->oPosX + dx;
    obj->oPosY = other->oPosY + dy;
    obj->oPosZ = other->oPosZ + dz;
}

s32 cur_obj_angle_to_home(void) {
    f32 dx = o->oHomeX - o->oPosX;
    f32 dz = o->oHomeZ - o->oPosZ;
    return atan2s(dz, dx);
}

void obj_set_gfx_pos_at_obj_pos(struct Object *obj1, struct Object *obj2) {
    vec3f_copy_y_off(obj1->header.gfx.pos, &obj2->oPosVec, obj2->oGraphYOffset);

    obj1->header.gfx.angle[0] = obj2->oMoveAnglePitch & 0xFFFF;
    obj1->header.gfx.angle[1] = obj2->oMoveAngleYaw & 0xFFFF;
    obj1->header.gfx.angle[2] = obj2->oMoveAngleRoll & 0xFFFF;
}

/**
 * Transform the vector at localTranslateIndex into the object's local
 * coordinates, and then add it to the vector at posIndex.
 */
void obj_translate_local(struct Object *obj, s16 posIndex, s16 localTranslateIndex) {
    Vec3f d;
    vec3f_copy(d, &obj->rawData.asF32[localTranslateIndex]);

    obj->rawData.asF32[posIndex + 0] +=
        ((obj->transform[0][0] * d[0]) + (obj->transform[1][0] * d[1]) + (obj->transform[2][0] * d[2]));
    obj->rawData.asF32[posIndex + 1] +=
        ((obj->transform[0][1] * d[0]) + (obj->transform[1][1] * d[1]) + (obj->transform[2][1] * d[2]));
    obj->rawData.asF32[posIndex + 2] +=
        ((obj->transform[0][2] * d[0]) + (obj->transform[1][2] * d[1]) + (obj->transform[2][2] * d[2]));
}

void obj_build_transform_from_pos_and_angle(struct Object *obj, s16 posIndex, s16 angleIndex) {
    Vec3f translate;
    vec3f_copy(translate, &obj->rawData.asF32[posIndex]);
    Vec3s rotation;
    vec3i_to_vec3s(rotation, &obj->rawData.asS32[angleIndex]);
    mtxf_rotate_zxy_and_translate(obj->transform, translate, rotation);
}

void obj_set_throw_matrix_from_transform(struct Object *obj) {
    if (obj->oFlags & OBJ_FLAG_UPDATE_TRANSFORM_FOR_THROW_MATRIX) {
        obj_build_transform_from_pos_and_angle(obj, O_POS_INDEX, O_FACE_ANGLE_INDEX);
        obj_apply_scale_to_transform(obj);
    }

    obj->header.gfx.throwMatrix = &obj->transform;

    obj_scale(obj, 1.0f);
}

void obj_build_transform_relative_to_parent(struct Object *obj) {
    struct Object *parent = obj->parentObj;

    obj_build_transform_from_pos_and_angle(obj, O_PARENT_RELATIVE_POS_INDEX, O_FACE_ANGLE_INDEX);
    obj_apply_scale_to_transform(obj);
    mtxf_mul(obj->transform, obj->transform, parent->transform);

    vec3f_copy(&obj->oPosVec, obj->transform[3]);

    obj->header.gfx.throwMatrix = &obj->transform;

    obj_scale(obj, 1.0f);
}

void obj_create_transform_from_self(struct Object *obj) {
    obj->oFlags &= ~OBJ_FLAG_TRANSFORM_RELATIVE_TO_PARENT;
    obj->oFlags |= OBJ_FLAG_SET_THROW_MATRIX_FROM_TRANSFORM;
    vec3f_copy(obj->transform[3], &obj->oPosVec);
}

void cur_obj_rotate_move_angle_using_vel(void) {
    vec3i_add(&o->oMoveAngleVec, &o->oAngleVelVec);
}

void cur_obj_rotate_face_angle_using_vel(void) {
    vec3i_add(&o->oFaceAngleVec, &o->oAngleVelVec);
}

void cur_obj_set_face_angle_to_move_angle(void) {
    vec3i_copy(&o->oFaceAngleVec, &o->oMoveAngleVec);
}

// removed unused arg: define allows for any number of args
s32 cur_obj_follow_path_new(void) {
    if (o->oPathedPrevWaypointFlags == 0) {
        o->oPathedPrevWaypoint = o->oPathedStartWaypoint;
        o->oPathedPrevWaypointFlags = WAYPOINT_FLAGS_INITIALIZED;
    }

    struct Waypoint *startWaypoint = o->oPathedStartWaypoint;
    struct Waypoint *lastWaypoint = o->oPathedPrevWaypoint;
    struct Waypoint *targetWaypoint;
    Vec3s prevToNext, objToNext;

    if ((lastWaypoint + 1)->flags != WAYPOINT_FLAGS_END) {
        targetWaypoint = lastWaypoint + 1;
    } else {
        targetWaypoint = startWaypoint;
    }

    o->oPathedPrevWaypointFlags = lastWaypoint->flags | WAYPOINT_FLAGS_INITIALIZED;

    vec3_diff(prevToNext, targetWaypoint->pos, lastWaypoint->pos);
    vec3_diff(objToNext, targetWaypoint->pos, &o->oPosVec);

    o->oPathedTargetYaw = atan2s(objToNext[2], objToNext[0]);
    o->oPathedTargetPitch = atan2s(sqrtf(sqr(objToNext[0]) + sqr(objToNext[2])), -objToNext[1]);

    // If dot(prevToNext, objToNext) <= 0 (i.e. reached other side of target waypoint)
    if (vec3_dot(prevToNext, objToNext) <= 0.0f) {
        o->oPathedPrevWaypoint = targetWaypoint;
        if ((targetWaypoint + 1)->flags == WAYPOINT_FLAGS_END) {
            return PATH_REACHED_END;
        } else {
            return PATH_REACHED_WAYPOINT;
        }
    }

    return PATH_NONE;
}

void chain_segment_init(struct ChainSegment *segment) {
    vec3_zero(segment->pos);
    vec3_zero(segment->angle);
}

f32 random_f32_around_zero(f32 diameter) {
    return random_float() * diameter - diameter / 2;
}

void obj_scale_random(struct Object *obj, f32 rangeLength, f32 minScale) {
    f32 scale = random_float() * rangeLength + minScale;
    obj_scale(obj, scale);
}

void obj_translate_xyz_random(struct Object *obj, f32 rangeLength) {
    obj->oPosX += random_f32_around_zero(rangeLength);
    obj->oPosY += random_f32_around_zero(rangeLength);
    obj->oPosZ += random_f32_around_zero(rangeLength);
}

void obj_translate_xz_gameplay(struct Object *obj, f32 rangeLength) {
    obj->oPosX += rng_centered(RNG_GAMEPLAY, rangeLength);
    obj->oPosZ += rng_centered(RNG_GAMEPLAY, rangeLength);
}

void obj_translate_xz_random(struct Object *obj, f32 rangeLength) {
    obj->oPosX += random_f32_around_zero(rangeLength);
    obj->oPosZ += random_f32_around_zero(rangeLength);
}

static void obj_build_vel_from_transform(struct Object *obj) {
    Vec3f vel = { obj->oLeftVel, obj->oUpVel, obj->oForwardVel };

    linear_mtxf_mul_vec3f(obj->transform, &obj->oVelVec, vel);
}

void cur_obj_set_pos_via_transform(void) {
    obj_build_transform_from_pos_and_angle(o, O_PARENT_RELATIVE_POS_INDEX, O_MOVE_ANGLE_INDEX);
    obj_build_vel_from_transform(o);
    vec3f_add(&o->oPosVec, &o->oVelVec);
}

s32 cur_obj_reflect_move_angle_off_wall(void) {
    return (s16) (o->oWallAngle - ((s16) o->oMoveAngleYaw - (s16) o->oWallAngle) + 0x8000);
}

void cur_obj_spawn_particles_with_priority(struct SpawnParticlesInfo *info,
                                           enum ParticlePriority priority) {
    struct Object *particle;
    s32 i;
    f32 scale;
    s32 numParticles = particle_budget_burst_count(priority, info->count);
    f32 sizeRange = info->sizeRange * 0.1f;
    f32 sizeBase = info->sizeBase * 0.1f;

    for (i = 0; i < numParticles; i++) {
        // Sample scale even for a failed allocation attempt to preserve shared RNG order.
        scale = random_float() * sizeRange + sizeBase;

        particle = try_spawn_particle(o, info->model, bhvWhitePuffExplosion, priority);
        if (particle == NULL) {
            break;
        }

        particle->oBehParams2ndByte = info->behParam;
        particle->oMoveAngleYaw = random_u16();
        particle->oGravity = info->gravity;
        particle->oDragStrength = info->dragStrength;

        particle->oPosY += info->offsetY;
        particle->oForwardVel = random_float() * info->forwardVelRange + info->forwardVelBase;
        particle->oVelY = random_float() * info->velYRange + info->velYBase;

        obj_scale(particle, scale);
    }
}

void cur_obj_spawn_particles(struct SpawnParticlesInfo *info) {
    cur_obj_spawn_particles_with_priority(info, PARTICLE_PRIORITY_FEEDBACK);
}

void obj_set_hitbox(struct Object *obj, struct ObjectHitbox *hitbox) {
    if (!(obj->oFlags & OBJ_FLAG_HITBOX_WAS_SET)) {
        obj->oFlags |= OBJ_FLAG_HITBOX_WAS_SET;

        obj->oInteractType = hitbox->interactType;
        obj->oDamageOrCoinValue = hitbox->damageOrCoinValue;
        obj->oHealth = hitbox->health;
        obj->oNumLootCoins = hitbox->numLootCoins;

        cur_obj_become_tangible();
    }

    obj->hitboxRadius = obj->header.gfx.scale[0] * hitbox->radius;
    obj->hitboxHeight = obj->header.gfx.scale[1] * hitbox->height;
    obj->hurtboxRadius = obj->header.gfx.scale[0] * hitbox->hurtboxRadius;
    obj->hurtboxHeight = obj->header.gfx.scale[1] * hitbox->hurtboxHeight;
    obj->hitboxDownOffset = obj->header.gfx.scale[1] * hitbox->downOffset;
}

s32 cur_obj_wait_then_blink(s32 timeUntilBlinking, s32 numBlinks) {
    if (o->oTimer >= timeUntilBlinking) {
        s32 timeBlinking = o->oTimer - timeUntilBlinking;
        if (timeBlinking & 0x1) {
            obj_set_blink_phase(o, TRUE);
            if (timeBlinking / 2 > numBlinks) {
                return TRUE;
            }
        } else {
            obj_set_blink_phase(o, FALSE);
        }
    }

    return FALSE;
}

s32 mario_has_ground_pound_impact(void) {
    return gMarioStates[0].metalFallGroundPoundImpact || gMarioStates[0].action == ACT_GROUND_POUND_LAND
           || (gMarioStates[0].waterGroundPoundImpact
               && (gMarioStates[0].action == ACT_FLUTTER_KICK
                   || gMarioStates[0].action == ACT_WATER_ACTION_END));
}

s32 cur_obj_is_mario_ground_pounding_platform(void) {
    return (gMarioObject->platform == o && gMarioStates[0].action == ACT_GROUND_POUND_LAND)
           || (gMarioStates[0].metalFallGroundPoundImpact
               && gMarioStates[0].metalFallGroundPoundFloorObject == o)
           || (mario_has_ground_pound_impact() && gMarioStates[0].waterGroundPoundImpact
               && gMarioStates[0].waterGroundPoundFloorObject == o);
}

void spawn_mist_particles(void) {
    spawn_mist_particles_variable(0, 0, 46.0f);
}

void spawn_mist_particles_with_sound(u32 soundMagic) {
    spawn_mist_particles_variable(0, 0, 46.0f);
    create_sound_spawner(soundMagic);
}

void cur_obj_push_mario_away(f32 radius) {
    f32 marioRelX = gMarioObject->oPosX - o->oPosX;
    f32 marioRelZ = gMarioObject->oPosZ - o->oPosZ;
    f32 marioDist = sqr(marioRelX) + sqr(marioRelZ);

    if (marioDist < sqr(radius)) {
        marioDist = (radius - sqrtf(marioDist)) / radius;
        //! If this function pushes Mario out of bounds, it will trigger Mario's
        //  oob failsafe
        gMarioStates[0].pos[0] += marioDist * marioRelX;
        gMarioStates[0].pos[2] += marioDist * marioRelZ;
    }
}

void cur_obj_push_mario_away_from_cylinder(f32 radius, f32 extentY) {
    if (absf(gMarioObject->oPosY - o->oPosY) < extentY) {
        cur_obj_push_mario_away(radius);
    }
}

void bhv_dust_smoke_loop(void) {
    vec3f_add(&o->oPosVec, &o->oVelVec);

    if (o->oSmokeTimer == 10) {
        obj_mark_for_deletion(o);
    }

    o->oSmokeTimer++;
}

s32 cur_obj_set_direction_table(s8 *pattern) {
    o->oToxBoxMovementPattern = pattern;
    o->oToxBoxMovementStep = 0;

    return *(s8 *) o->oToxBoxMovementPattern;
}

s32 cur_obj_progress_direction_table(void) {
    s8 action;
    s8 *pattern = o->oToxBoxMovementPattern;
    s32 nextStep = o->oToxBoxMovementStep + 1;

    if (pattern[nextStep] != -1) {
        action = pattern[nextStep];
        o->oToxBoxMovementStep++;
    } else {
        action = pattern[0];
        o->oToxBoxMovementStep = 0;
    }

    return action;
}

void cur_obj_scale_over_time(s32 axis, s32 times, f32 start, f32 end) {
    f32 scale = ((end - start) * ((f32) o->oTimer / times)) + start;

    if (axis & SCALE_AXIS_X) {
        o->header.gfx.scale[0] = scale;
    }

    if (axis & SCALE_AXIS_Y) {
        o->header.gfx.scale[1] = scale;
    }

    if (axis & SCALE_AXIS_Z) {
        o->header.gfx.scale[2] = scale;
    }
}

void cur_obj_set_pos_to_home_with_debug(void) {
    vec3_sum(&o->oPosVec, &o->oHomeVec, gDebugInfo[DEBUG_PAGE_ENEMYINFO]);

    cur_obj_scale(gDebugInfo[DEBUG_PAGE_ENEMYINFO][3] / 100.0f + 1.0f);
}

s32 cur_obj_is_mario_on_platform(void) {
    return gMarioObject->platform == o;
}

s32 cur_obj_shake_y_until(s32 cycles, s32 amount) {
    if (o->oTimer & 0x1) {
        o->oPosY -= amount;
        // Return FALSE since o->oTimer can't be equal to (cycles * 2) if it is odd.
        return FALSE;
    } else {
        o->oPosY += amount;
    }

    return o->oTimer == cycles * 2;
}

void cur_obj_call_action_function(ObjActionFunc actionFunctions[]) {
    ObjActionFunc actionFunction = actionFunctions[o->oAction];
    actionFunction();
}

s32 cur_obj_mario_far_away(void) {
    Vec3f d;
    vec3f_diff(d, &o->oHomeVec, &gMarioObject->oPosVec);

    return o->oDistanceToMario > 2000.0f && vec3_sumsq(d) > sqr(2000.0f);
}

s32 is_mario_moving_fast_or_in_air(s32 speedThreshold) {
    return (gMarioState->forwardVel > speedThreshold || (gMarioState->action & ACT_FLAG_AIR));
}

s32 is_item_in_array(s8 item, s8 *array) {
    while (*array != -1) {
        if (*array == item) {
            return TRUE;
        }

        array++;
    }

    return FALSE;
}

// Match the basement enclosure's octagon and its two entrance passages.
// Include the doorways so collision is published before Mario crosses the threshold.
s32 bbh_merry_go_round_is_active(void) {
    if (gMarioState == NULL) {
        return TRUE;
    }
    f32 x = gMarioState->pos[0];
    f32 y = gMarioState->pos[1];
    f32 z = gMarioState->pos[2];
    if (y < -2764.0f || y > -1433.0f) {
        return FALSE;
    }
    if (x >= -1945.0f && x <= 1536.0f && z >= -101.0f && z <= 512.0f) {
        return TRUE;
    }
    return x >= -1433.0f && x <= 1024.0f && z >= -1023.0f && z <= 1434.0f && x + z >= -1739.0f
           && x + z <= 1741.0f && x - z >= -2150.0f && x - z <= 1330.0f;
}

s32 bbh_merry_go_round_object_is_dormant(struct Object *obj) {
    if (gCurrLevelNum != LEVEL_BBH) {
        return FALSE;
    }
    s32 interior =
        obj_has_behavior(obj, bhvMerryGoRoundBooManager) || obj_has_behavior(obj, bhvMerryGoRoundBoo)
        || obj_has_behavior(obj, bhvMerryGoRoundBigBoo) || obj_has_behavior(obj, bhvFlamethrower);
    if (obj_has_behavior(obj, bhvFlamethrowerFlame)) {
        struct Object *parent = obj->parentObj;
        interior = parent != NULL && obj_has_behavior(parent, bhvFlamethrower);
    } else if (obj_has_behavior(obj, bhvCoinInsideBoo)) {
        struct Object *parent = obj->parentObj;
        interior = obj->oAction == COIN_INSIDE_BOO_ACT_CARRIED && parent != NULL
                   && obj_has_behavior(parent, bhvMerryGoRoundBoo);
    }
    return interior && !bbh_merry_go_round_is_active();
}

// Preserve native hidden states and animation clocks across enclosure suspension.
s32 bbh_merry_go_round_update_dormancy(struct Object *obj) {
    if (bbh_merry_go_round_object_is_dormant(obj)) {
        if (!(obj->activeFlags & ACTIVE_FLAG_CAROUSEL_DORMANT)) {
            if (obj->header.gfx.node.flags & GRAPH_RENDER_ACTIVE) {
                obj->activeFlags |= ACTIVE_FLAG_CAROUSEL_RENDER_SAVED;
            }
            if (obj->header.gfx.node.flags & GRAPH_RENDER_HAS_ANIMATION) {
                obj->activeFlags |= ACTIVE_FLAG_CAROUSEL_ANIMATION_SAVED;
            }
        }
        obj->activeFlags |= ACTIVE_FLAG_CAROUSEL_DORMANT;
        obj->header.gfx.node.flags &= ~(GRAPH_RENDER_ACTIVE | GRAPH_RENDER_HAS_ANIMATION);
        return TRUE;
    }
    if (obj->activeFlags & ACTIVE_FLAG_CAROUSEL_DORMANT) {
        if (obj->activeFlags & ACTIVE_FLAG_CAROUSEL_RENDER_SAVED) {
            obj->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
        }
        if (obj->activeFlags & ACTIVE_FLAG_CAROUSEL_ANIMATION_SAVED) {
            obj->header.gfx.node.flags |= GRAPH_RENDER_HAS_ANIMATION;
        }
        obj->activeFlags &= ~(ACTIVE_FLAG_CAROUSEL_DORMANT | ACTIVE_FLAG_CAROUSEL_RENDER_SAVED
                              | ACTIVE_FLAG_CAROUSEL_ANIMATION_SAVED);
    }
    return FALSE;
}

Gfx *geo_switch_bbh_merry_go_round(s32 callContext, struct GraphNode *node, UNUSED void *context) {
    struct GraphNodeSwitchCase *switchCase = (struct GraphNodeSwitchCase *) node;
    switchCase->selectedCase = callContext == GEO_CONTEXT_RENDER && bbh_merry_go_round_is_active();
    return NULL;
}

void bhv_init_room(void) {
    o->oRoom = get_room_at_pos(o->oPosX, o->oPosY, o->oPosZ);
}

s32 cur_obj_is_mario_in_room(void) {
    if (o->oRoom != -1 && gMarioCurrentRoom != 0) {
        if (gMarioCurrentRoom == o->oRoom // Object is in Mario's room.
            || gDoorAdjacentRooms[gMarioCurrentRoom].forwardRoom
                   == o->oRoom // Object is in the transition room's forward  room.
            || gDoorAdjacentRooms[gMarioCurrentRoom].backwardRoom
                   == o->oRoom // Object is in the transition room's backward room.
        ) {
            return MARIO_INSIDE_ROOM;
        }

        return MARIO_OUTSIDE_ROOM;
    }

    return MARIO_ROOM_UNDEFINED;
}

void cur_obj_enable_rendering_in_room(void) {
    cur_obj_enable_rendering();
    o->activeFlags &= ~ACTIVE_FLAG_IN_DIFFERENT_ROOM;
    gNumRoomedObjectsInMarioRoom++;
}

void cur_obj_disable_rendering_in_room(void) {
    cur_obj_disable_rendering();
    o->activeFlags |= ACTIVE_FLAG_IN_DIFFERENT_ROOM;
    gNumRoomedObjectsNotInMarioRoom++;
}

s32 cur_obj_set_hitbox_and_die_if_attacked(struct ObjectHitbox *hitbox, s32 deathSound,
                                           s32 noLootCoins) {
    s32 interacted = FALSE;

    obj_set_hitbox(o, hitbox);

    if (noLootCoins) {
        o->oNumLootCoins = 0;
    }

    if (o->oInteractStatus & INT_STATUS_INTERACTED) {
        if (o->oInteractStatus & INT_STATUS_WAS_ATTACKED) {
            player_stats_enemy_damaged(o);
            player_stats_enemy_defeated(o);
            spawn_mist_particles();
            obj_spawn_loot_yellow_coins(o, o->oNumLootCoins, 20.0f);
            obj_mark_for_deletion(o);
            create_sound_spawner(deathSound);
        } else {
            interacted = TRUE;
        }
    }

    o->oInteractStatus = INT_STATUS_NONE;
    return interacted;
}

void obj_explode_and_spawn_coins(f32 mistSize, s32 coinType) {
    player_stats_enemy_defeated(o);
    spawn_mist_particles_variable(0, 0, mistSize);
    spawn_triangle_break_particles(30, MODEL_DIRT_ANIMATION, 3.0f,
                                   TINY_DIRT_PARTICLE_ANIM_STATE_YELLOW);
    obj_mark_for_deletion(o);

    if (coinType == COIN_TYPE_YELLOW) {
        obj_spawn_loot_yellow_coins(o, o->oNumLootCoins, 20.0f);
    } else if (coinType == COIN_TYPE_BLUE) {
        obj_spawn_loot_blue_coins(o, o->oNumLootCoins, 20.0f, 150);
    }
}

void obj_set_collision_data(struct Object *obj, const void *segAddr) {
    obj->collisionData = segmented_to_virtual(physics_lab_actor_asset(obj->behavior, segAddr));
}

void cur_obj_if_hit_wall_bounce_away(void) {
    if (o->oMoveFlags & OBJ_MOVE_HIT_WALL) {
        o->oMoveAngleYaw = o->oWallAngle;
    }
}

s32 cur_obj_hide_if_mario_far_away_y(f32 distY) {
    if (absf(o->oPosY - gMarioObject->oPosY) < distY) {
        cur_obj_unhide();
        return FALSE;
    } else {
        cur_obj_hide();
        return TRUE;
    }
}

Gfx *geo_offset_klepto_held_object(s32 callContext, struct GraphNode *node, UNUSED Mat4 mtx) {
    if (callContext == GEO_CONTEXT_RENDER) {
        vec3s_set(((struct GraphNodeTranslationRotation *) node->next)->translation, 300, 300, 0);
    }

    return NULL;
}

s32 obj_is_hidden(struct Object *obj) {
    if (obj->header.gfx.node.flags & GRAPH_RENDER_INVISIBLE) {
        return TRUE;
    } else {
        return FALSE;
    }
}

void enable_time_stop(void) {
    gTimeStopState |= TIME_STOP_ENABLED;
}

void disable_time_stop(void) {
    gTimeStopState &= ~TIME_STOP_ENABLED;
}

void set_time_stop_flags(s32 flags) {
    gTimeStopState |= flags;
}

void clear_time_stop_flags(s32 flags) {
    gTimeStopState = gTimeStopState & (flags ^ 0xFFFFFFFF);
}

// Readiness query only: does not select an object or start dialogue.
s32 cur_obj_can_mario_activate_textbox(f32 lateralRadius, f32 maxMarioHeightAboveObject,
                                       UNUSED s32 unused) {
    return (o->oDistanceToMario < 1500.0f && o->oPosY < gMarioObject->oPosY + 160.0f
            && gMarioObject->oPosY < o->oPosY + maxMarioHeightAboveObject
            && !(gMarioStates[0].action & ACT_FLAG_AIR)
            && lateral_dist_between_objects(o, gMarioObject) < lateralRadius && mario_ready_to_speak());
}

s32 cur_obj_can_mario_activate_textbox_2(f32 lateralRadius, f32 maxMarioHeightAboveObject) {
    // The legacy third argument is ignored, including this wrapper's value.
    return cur_obj_can_mario_activate_textbox(lateralRadius, maxMarioHeightAboveObject, 0x1000);
}

static void cur_obj_end_dialog(s32 dialogFlags, s32 dialogResult) {
    o->oDialogResponse = dialogResult;
    o->oDialogState++;

    if (!(dialogFlags & DIALOG_FLAG_TIME_STOP_ENABLED)) {
        set_mario_npc_dialog(MARIO_DIALOG_STOP);
    }
}

s32 cur_obj_update_dialog(s32 actionArg, s32 dialogFlags, s32 dialogID, UNUSED s32 unused) {
    s32 dialogResponse = DIALOG_RESPONSE_NONE;

    switch (o->oDialogState) {
#ifdef BUGFIX_DIALOG_TIME_STOP
        case DIALOG_STATUS_ENABLE_TIME_STOP:
            // Wait for Mario to be ready to speak, and then enable time stop
            if (mario_ready_to_speak() || gMarioState->action == ACT_READING_NPC_DIALOG) {
                gTimeStopState |= TIME_STOP_ENABLED;
                o->activeFlags |= ACTIVE_FLAG_INITIATED_TIME_STOP;
                o->oDialogState++;
            } else {
                break;
            }
            // Fall through so that Mario's action is interrupted immediately
            // after time is stopped
            FALL_THROUGH;
#else
        case DIALOG_STATUS_ENABLE_TIME_STOP:
            //! We enable time stop even if Mario is not ready to speak. This
            //  allows us to move during time stop as long as Mario never enters
            //  an action that can be interrupted with text.
            if (gMarioState->health > 0) {
                gTimeStopState |= TIME_STOP_ENABLED;
                o->activeFlags |= ACTIVE_FLAG_INITIATED_TIME_STOP;
                o->oDialogState++;
            }
            break;
#endif
        case DIALOG_STATUS_INTERRUPT:
            // Interrupt until Mario is actually speaking with the NPC
            if (set_mario_npc_dialog(actionArg) == MARIO_DIALOG_STATUS_SPEAK) {
                o->oDialogState++;
            }
            break;

        case DIALOG_STATUS_START_DIALOG:
            // Starts dialog, depending of the flag defined, it calls
            // a default dialog or a dialog with response.
            if (dialogFlags & DIALOG_FLAG_TEXT_RESPONSE) {
                create_dialog_box_with_response(dialogID);
            } else if (dialogFlags & DIALOG_FLAG_TEXT_DEFAULT) {
                create_dialog_box(dialogID);
            }
            o->oDialogState++;
            break;

        case DIALOG_STATUS_STOP_DIALOG:
            // Stops dialog, if the flag dialog response was called
            // then it defines the value to let the object do the rest.
            if (dialogFlags & DIALOG_FLAG_TEXT_RESPONSE) {
                if (gDialogResponse != DIALOG_RESPONSE_NONE) {
                    cur_obj_end_dialog(dialogFlags, gDialogResponse);
                }
            } else if (dialogFlags & DIALOG_FLAG_TEXT_DEFAULT) {
                if (get_dialog_id() == DIALOG_NONE) {
                    cur_obj_end_dialog(dialogFlags, DIALOG_RESPONSE_NOT_DEFINED);
                }
            } else {
                cur_obj_end_dialog(dialogFlags, DIALOG_RESPONSE_NOT_DEFINED);
            }
            break;

        case DIALOG_STATUS_DISABLE_TIME_STOP:
            // Ordinary completion releases time stop. The flag retains Mario's NPC
            // action for caller-owned follow-up; otherwise wait for that action to exit.
            if (gMarioState->action != ACT_READING_NPC_DIALOG
                || (dialogFlags & DIALOG_FLAG_TIME_STOP_ENABLED)) {
                gTimeStopState &= ~TIME_STOP_ENABLED;
                o->activeFlags &= ~ACTIVE_FLAG_INITIATED_TIME_STOP;
                dialogResponse = o->oDialogResponse;
                o->oDialogState = DIALOG_STATUS_ENABLE_TIME_STOP;
            }
            break;

        default:
            o->oDialogState = DIALOG_STATUS_ENABLE_TIME_STOP;
            break;
    }

    return dialogResponse;
}

s32 cur_obj_update_dialog_with_cutscene(s32 actionArg, s32 dialogFlags, s32 cutsceneId, s32 dialogID) {
    s32 dialogResponse = DIALOG_RESPONSE_NONE;
    s32 doneTurning = TRUE;

    switch (o->oDialogState) {
#ifdef BUGFIX_DIALOG_TIME_STOP
        case DIALOG_STATUS_ENABLE_TIME_STOP:
            // Wait for Mario to be ready to speak, and then enable time stop
            if (mario_ready_to_speak() || gMarioState->action == ACT_READING_NPC_DIALOG) {
                gTimeStopState |= TIME_STOP_ENABLED;
                o->activeFlags |= ACTIVE_FLAG_INITIATED_TIME_STOP;
                o->oDialogState++;
                o->oDialogResponse = DIALOG_RESPONSE_NONE;
            } else {
                break;
            }
            // Fall through so that Mario's action is interrupted immediately
            // after time is stopped
            FALL_THROUGH;
#else
        case DIALOG_STATUS_ENABLE_TIME_STOP:
            //! We enable time stop even if Mario is not ready to speak. This
            //  allows us to move during time stop as long as Mario never enters
            //  an action that can be interrupted with text.
            if (gMarioState->health > 0) {
                gTimeStopState |= TIME_STOP_ENABLED;
                o->activeFlags |= ACTIVE_FLAG_INITIATED_TIME_STOP;
                o->oDialogState++;
                o->oDialogResponse = DIALOG_RESPONSE_NONE;
            }
            break;
#endif
        case DIALOG_STATUS_INTERRUPT:
            // Additional flag that makes the NPC rotate towards to Mario
            if (dialogFlags & DIALOG_FLAG_TURN_TO_MARIO) {
                doneTurning = cur_obj_rotate_yaw_toward(obj_angle_to_object(o, gMarioObject), 0x800);
                // Failsafe just in case it takes more than 33 frames somehow
                if (o->oDialogResponse > DIALOG_RESPONSE_MAXIMUM) {
                    doneTurning = TRUE;
                }
            }
            // Interrupt status until Mario is actually speaking with the NPC and if the
            // object is done turning to Mario
            if (set_mario_npc_dialog(actionArg) == MARIO_DIALOG_STATUS_SPEAK && doneTurning) {
                o->oDialogResponse = DIALOG_RESPONSE_NONE;
                o->oDialogState++;
            } else {
                o->oDialogResponse++; // Entry-update count here; reused as the cutscene result later.
            }
            break;

        case DIALOG_STATUS_START_DIALOG:
            // Special check for Cap Switch cutscene since the cutscene itself
            // handles what dialog should use
            if (cutsceneId == CUTSCENE_CAP_SWITCH_PRESS) {
                if ((o->oDialogResponse = cutscene_object_without_dialog(cutsceneId, o))) {
                    o->oDialogState++;
                }
            } else {
                // General dialog cutscene function, most of the time
                // the "CUTSCENE_DIALOG" cutscene is called
                if ((o->oDialogResponse = cutscene_object_with_dialog(cutsceneId, o, dialogID))) {
                    o->oDialogState++;
                }
            }
            break;

        case DIALOG_STATUS_STOP_DIALOG:
            // If flag defined, keep time stop enabled until the object
            // decided to disable it independently
            if (dialogFlags & DIALOG_FLAG_TIME_STOP_ENABLED) {
                dialogResponse = o->oDialogResponse;
                o->oDialogState = DIALOG_STATUS_ENABLE_TIME_STOP;
            } else if (gMarioState->action != ACT_READING_NPC_DIALOG) {
                // Mario has left the NPC action; release the time-stop bit and initiator flag.
                gTimeStopState &= ~TIME_STOP_ENABLED;
                o->activeFlags &= ~ACTIVE_FLAG_INITIATED_TIME_STOP;
                dialogResponse = o->oDialogResponse;
                o->oDialogState = DIALOG_STATUS_ENABLE_TIME_STOP;
            } else {
                // Request the turn-away phase; completion waits for Mario to leave the action.
                set_mario_npc_dialog(MARIO_DIALOG_STOP);
            }
            break;
    }

    return dialogResponse;
}

void cur_obj_align_gfx_with_floor(void) {
    struct Surface *floor;
    Vec3f position;

    vec3f_copy(position, &o->oPosVec);

    find_floor(position[0], position[1], position[2], &floor);
    if (floor != NULL) {
        Vec3f floorNormal;
        surface_normal_to_vec3f(floorNormal, floor);

        mtxf_align_terrain_normal(o->transform, floorNormal, position, o->oFaceAngleYaw);
        o->header.gfx.throwMatrix = &o->transform;
    }
}

UNUSED s32 mario_is_within_rectangle(s16 minX, s16 maxX, s16 minZ, s16 maxZ) {
    if (gMarioObject->oPosX < minX || maxX < gMarioObject->oPosX) {
        return FALSE;
    }

    if (gMarioObject->oPosZ < minZ || maxZ < gMarioObject->oPosZ) {
        return FALSE;
    }

    return TRUE;
}

void cur_obj_shake_screen(s32 shake) {
    set_camera_shake_from_point(shake, o->oPosX, o->oPosY, o->oPosZ);
}

s32 obj_attack_collided_from_other_object(struct Object *attacker) {
    s32 arenaBobomb = attacker->bowserArenaOwner != NULL && obj_has_behavior(attacker, bhvBobomb);
    s32 targetCount = attacker->numCollidedObjs;
    if (arenaBobomb) {
        if (attacker->oAction != BOBOMB_ACT_LAUNCHED) {
            return FALSE;
        }
    } else {
        targetCount = MIN(targetCount, 1);
    }

    for (s32 i = 0; i < targetCount; i++) {
        struct Object *target = attacker->collidedObjs[i];
        if (arenaBobomb
            && (target == attacker->bowserArenaOwner || obj_has_behavior(target, bhvBowserBodyAnchor)
                || obj_has_behavior(target, bhvBowserTailAnchor)
                || obj_has_behavior(target, bhvFlamethrower)
                || obj_has_behavior(target, bhvFlamethrowerFlame))) {
            continue;
        }
        if (target != gMarioObject) {
            player_stats_inherit_attack(attacker, target);
            target->oInteractStatus |= INT_STATUS_TOUCHED_MARIO | INT_STATUS_WAS_ATTACKED
                                       | INT_STATUS_INTERACTED | INT_STATUS_TOUCHED_BOB_OMB;
            return TRUE;
        }
    }

    return FALSE;
}

s32 cur_obj_was_attacked_or_ground_pounded(void) {
    s32 attacked = FALSE;

    if ((o->oInteractStatus & INT_STATUS_INTERACTED)
        && (o->oInteractStatus & INT_STATUS_WAS_ATTACKED)) {
        attacked = TRUE;
    }

    if (cur_obj_is_mario_ground_pounding_platform()) {
        attacked = TRUE;
    }

    o->oInteractStatus = INT_STATUS_NONE;
    return attacked;
}

void obj_copy_behavior_params(struct Object *dst, struct Object *src) {
    dst->oBehParams = src->oBehParams;
    dst->oBehParams2ndByte = src->oBehParams2ndByte;
}

void cur_obj_init_animation_and_anim_frame(s32 animIndex, s32 animFrame) {
    cur_obj_init_animation_with_sound(animIndex);
    o->header.gfx.animInfo.animFrame = animFrame;
}

s32 cur_obj_init_animation_and_check_if_near_end(s32 animIndex) {
    cur_obj_init_animation_with_sound(animIndex);
    return cur_obj_check_if_near_animation_end();
}

void cur_obj_init_animation_and_extend_if_at_end(s32 animIndex) {
    cur_obj_init_animation_with_sound(animIndex);
    cur_obj_extend_animation_if_at_end();
}

s32 cur_obj_check_grabbed_mario(void) {
    if (o->oInteractStatus & INT_STATUS_GRABBED_MARIO) {
        o->oKingBobombHoldingMarioState = HELD_HELD;
        cur_obj_become_intangible();
        return TRUE;
    }

    return FALSE;
}

s32 sPlayerGrabReleaseState;

s32 player_performed_grab_escape_action(void) {
    if (gPlayer1Controller->stickMag < 30.0f) {
        sPlayerGrabReleaseState = FALSE;
    }

    if (!sPlayerGrabReleaseState && (gPlayer1Controller->stickMag > 40.0f)) {
        sPlayerGrabReleaseState = TRUE;
        return TRUE;
    }

    if (gPlayer1Controller->buttonPressed & (A_BUTTON | B_BUTTON | Z_TRIG)) {
        return TRUE;
    }

    return FALSE;
}

void cur_obj_unused_play_footstep_sound(s32 animFrame1, s32 animFrame2, s32 sound) {
    if (cur_obj_check_anim_frame(animFrame1) || cur_obj_check_anim_frame(animFrame2)) {
        cur_obj_play_sound_2(sound);
    }
}

void enable_time_stop_including_mario(void) {
    gTimeStopState |= TIME_STOP_ENABLED | TIME_STOP_MARIO_AND_DOORS;
    o->activeFlags |= ACTIVE_FLAG_INITIATED_TIME_STOP;
}

void disable_time_stop_including_mario(void) {
    gTimeStopState &= ~(TIME_STOP_ENABLED | TIME_STOP_MARIO_AND_DOORS);
    o->activeFlags &= ~ACTIVE_FLAG_INITIATED_TIME_STOP;
}

s32 cur_obj_check_interacted(void) {
    if (o->oInteractStatus & INT_STATUS_INTERACTED) {
        o->oInteractStatus = INT_STATUS_NONE;
        return TRUE;
    } else {
        return FALSE;
    }
}

void cur_obj_spawn_loot_blue_coin(void) {
    if (bowser_arena_try_drop_coin(o)) {
        return;
    }
    if (o->oNumLootCoins >= 5) {
        spawn_object(o, MODEL_BLUE_COIN, bhvMrIBlueCoin);
        o->oNumLootCoins -= 5;
    }
}

void cur_obj_spawn_star_at_y_offset(f32 targetX, f32 targetY, f32 targetZ, f32 offsetY) {
    f32 objectPosY = o->oPosY;
    o->oPosY += offsetY + gDebugInfo[DEBUG_PAGE_ENEMYINFO][0];
    spawn_default_star(targetX, targetY, targetZ);
    o->oPosY = objectPosY;
}
