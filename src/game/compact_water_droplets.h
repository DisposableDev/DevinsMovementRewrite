#ifndef COMPACT_WATER_DROPLETS_H
#define COMPACT_WATER_DROPLETS_H

#include "types.h"

struct CompactWaterDroplet;
struct WaterDropletParams;

// One entry per update. The next emitter runs before the oldest bubble expires.
#define PLUNGE_BUBBLE_LIFETIME 35
#define PLUNGE_BUBBLE_CAPACITY (PLUNGE_BUBBLE_LIFETIME + 1)
struct PlungeBubble {
    Vec3f pos;
    f32 scaleX, scaleY;
    u16 phaseX, phaseY, rateX, rateY;
    s16 areaIndex;
    u8 age;
};

extern struct PlungeBubble gPlungeBubbles[PLUNGE_BUBBLE_CAPACITY];
extern s32 gPlungeBubbleCount;
void compact_plunge_bubble_spawn(struct Object *parent);
void compact_plunge_bubbles_update(void);

// Shared with the ordinary eight-puff box effect.
extern const f32 gWdwMistDirs[8][2];
extern const f32 gWdwMistVel[8][13][2];
extern const f32 gWdwMistFade[12];

// FALSE leaves the entire burst to the pressure-aware object path.
s32 compact_spawn_box_burst(struct Object *box);
s32 compact_wdw_breath_spawn(struct Object *parent, s32 vanish);

s32 compact_water_droplet_spawn(struct Object *parent, const struct WaterDropletParams *params,
                                f32 startY);
void compact_water_droplets_reset(void);
// Sample the frame deadline once after object updates, before drawing any effects.
void compact_effects_update_draw_budget(void);
void compact_draw_water_pass(void);
void compact_water_droplets_unload_area(s32 areaIndex);
struct CompactWaterDroplet *compact_water_droplets_first(void);
struct CompactWaterDroplet *compact_water_droplet_skip_freed(struct CompactWaterDroplet *drop);
struct CompactWaterDroplet *compact_update_box_particle_run(struct CompactWaterDroplet *drop,
                                                            const struct Object *nextObject,
                                                            s32 *updated);
s32 compact_effect_reclaim(s32 incomingPriority, const struct Object *objectVictim);
s32 compact_water_droplet_precedes(const struct CompactWaterDroplet *drop, const struct Object *obj);
struct CompactWaterDroplet *compact_water_droplet_update(struct CompactWaterDroplet *drop);

void geo_draw_compact_effect(Vec3f pos, f32 scale, s16 areaIndex, s32 model, s16 pitch, s16 yaw,
                             s32 animState, s32 opacity);
void geo_draw_water_droplet(Vec3f pos, f32 scale, s16 areaIndex);
void geo_draw_wdw_breath(Vec3f pos, f32 scaleX, f32 scaleY, s16 areaIndex);

#endif
