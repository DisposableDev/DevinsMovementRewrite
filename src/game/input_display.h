#ifndef INPUT_DISPLAY_H
#define INPUT_DISPLAY_H

#include <PR/mbi.h>
#include <PR/ultratypes.h>

#include "input_history.h"

struct Controller;

#define INPUT_DISPLAY_CONTENT_LEFT 120
// Include the paired percentage and its outline in the clean pause snapshot.
#define INPUT_DISPLAY_BACKGROUND_WIDTH 124
#define INPUT_DISPLAY_FOOTER_LEFT (INPUT_DISPLAY_BACKGROUND_WIDTH + 4)

enum {
    INPUT_HISTORY_GLYPH_COMMANDS = 256,
    INPUT_HISTORY_DIGIT_RUNS = 2 * INPUT_HISTORY_LENGTH,
};

struct InputHistoryGlyphs {
    Gfx commands[INPUT_HISTORY_GLYPH_COMMANDS];
    u32 entryKeys[INPUT_HISTORY_LENGTH];
    s16 left;
    u8 firstRow, controller, numbers, ready;
};

struct InputHistoryDigitRun {
    s16 x, y;
    char digits[INPUT_HISTORY_COUNT_TEXT_SIZE];
};

struct InputHistoryDigitCommands {
    struct InputHistoryDigitRun run;
    s32 length;
    Gfx commands[3 * (INPUT_HISTORY_COUNT_TEXT_SIZE - 1)];
};

// Sample physical controller input once per game-loop frame, before gameplay remapping.
// stickMag is deadzone-adjusted; raw axes determine angle and history sector.
void input_display_update(const struct Controller *controller);
// Upper bound on graphics commands needed to draw the current overlay, including cache misses.
s32 input_display_render_commands(void);
void render_input_display(void);
void input_display_set_history_cache(struct InputHistoryGlyphs *glyphs,
                                     struct InputHistoryDigitCommands *digits);
// Exclusive right edge and first row of the clean framebuffer capture.
s32 input_display_background_right(void);
s32 input_display_background_top(void);
// Exclusive range of clean rows to omit, or two zeroes when capturing every row.
void input_display_background_gap(s32 *top, s32 *bottom);
// TRUE when history glyphs can use the optional graphics cache.
s32 input_display_history_cache_enabled(void);
u32 input_display_finished_cache_size(void);
void input_display_set_finished_cache(void *entries);
// TRUE when either overlay drawing preference is enabled.
s32 input_display_enabled(void);

#endif
