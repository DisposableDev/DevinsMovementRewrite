#ifndef GAME_TIMING_RUNTIME_H
#define GAME_TIMING_RUNTIME_H

#include <PR/ultratypes.h>

struct Object;
void game_timing_runtime_entered(void);
// Follow the penguin's reward star on the eligibility HUD during the race.
void game_timing_runtime_penguin_race(s32 accepted);
// Called before world updates; running is the play-mode gate, refined by world state.
void game_timing_runtime_update(s32 running);
// The cap countdown reads the same world-clock decision during Mario's update.
s32 game_timing_runtime_cap_clock_running(void);
void game_timing_runtime_coin(struct Object *obj);
void game_timing_runtime_power_cap(u32 capFlag);
void game_timing_runtime_star(struct Object *obj, u32 star);
void game_timing_runtime_bowser_defeated(void);
// Visible result for the latest star collection, including after the exit warp.
u8 game_timing_runtime_completed_badges(void);
// Result while the player celebrates a star that keeps them in the course.
u8 game_timing_runtime_no_exit_badges(void);
// Reserve one shared row for badges and counters beside the input display.
u8 game_timing_uses_badge_row(void);
u8 game_timing_visible_badges(void);
void game_timing_render_hud(u8 alpha, u8 badges);

#endif
