#ifndef GAME_OPTIONS_INPUT_H
#define GAME_OPTIONS_INPUT_H

#include <PR/ultratypes.h>

#define GAME_OPTIONS_INPUT_DIALOGUE 2
#define GAME_OPTIONS_INPUT_DEBUG_FLY 4
#define GAME_OPTIONS_INPUT_PAUSE 8
#define GAME_OPTIONS_INPUT_WARP 16

void game_options_input_init(void);
s32 game_options_input_has_gamecube(void);
// First file select inherits boot samples. Later visits start a fresh check.
void game_options_keyboard_begin_file_select(void);
void game_options_keyboard_note_click(void);
s32 game_options_keyboard_finish(void);
// Select after a completed physical poll, before demos replace any pad data.
void game_options_input_select(s32 menu, s32 demo);
void game_options_input_read(s32 menu, s32 demo);
struct Controller;
// Calibrated camera input before inversion, shortcuts or camera motion scaling.
s32 game_options_input_camera_sample(struct Controller *stick);
// Returns whether the selected source is available and writes axes in the usual 64-unit range.
s32 game_options_input_camera_stick(f32 *x, f32 *y);
// Once the stick supplies a C-button, suppress camera shortcuts for that R hold.
s32 game_options_input_camera_stick_consumes_r(void);
// D-pad directions reserved for keyboard speed during this input sample.
u16 game_options_input_keyboard_speed_buttons(void);
u16 game_options_input_display_buttons(u16 physicalButtons);
s32 game_options_input_take_disconnect(void);

#endif
