#ifndef BOB_HEADER_H
#define BOB_HEADER_H

#include "types.h"

// geo
extern const GeoLayout bob_geo_000440[];
extern const GeoLayout bob_geo_000458[];
extern const GeoLayout bob_geo_000470[];
extern const GeoLayout bob_geo_000488[];

// leveldata
extern const Gfx bob_area1_terrain_batch[];
extern const Gfx bob_seg7_dl_0700A470[];
extern const Gfx bob_seg7_dl_0700A920[];
extern const Gfx bob_seg7_dl_0700E458[];
extern const Gfx bob_seg7_dl_0700E768[];
extern const Gfx bob_seg7_dl_0700E8A0[];
extern const Collision bob_seg7_collision_level[];
extern const MacroObject bob_seg7_macro_objs[];
extern const Collision bob_seg7_collision_chain_chomp_gate[];
extern const Collision bob_seg7_collision_bridge[];
extern const Collision bob_seg7_collision_gate[];
extern const Trajectory bob_seg7_metal_ball_path0[];
extern const Trajectory bob_seg7_metal_ball_path1[];
extern const Trajectory bob_seg7_trajectory_koopa[];

// script
extern const LevelScript level_bob_entry[];

struct GraphNode;
extern const Gfx bob_area1_terrain_batch_far_west[];
extern const Gfx bob_area1_terrain_batch_far_south[];
extern const Gfx bob_area1_terrain_batch_far[];
extern const Gfx bob_area1_terrain_batch_behind_wall[];
Gfx *geo_switch_bob_terrain(s32 callContext, struct GraphNode *node, void *context);

#endif
