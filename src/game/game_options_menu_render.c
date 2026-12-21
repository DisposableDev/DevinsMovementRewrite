#include "game_options_menu.h"

#include "sm64.h"
#include "game_init.h"
#include "ingame_menu.h"
#include "libc/stdio.h"
#include "player_stats_menu.h"
#include "segment2.h"

#define OPTIONS_ROWS 4
#define OPTIONS_HELP_GRAY 192
#define OPTIONS_RIGHT_X (SCREEN_WIDTH - 24)

// Native input/graphics adapters keep the menu state independent of engine services.
s32 game_options_menu_update_controller(void) {
    static const u16 nativeButtons[] = { U_JPAD,   D_JPAD, L_JPAD, R_JPAD, A_BUTTON,
                                         B_BUTTON, L_TRIG, R_TRIG, Z_TRIG };
    u16 held = 0;
    u16 pressed = 0;
    u8 stick = 0;
    for (s32 i = 0; i < ARRAY_COUNT(nativeButtons); i++) {
        if (gPlayer1Controller->buttonDown & nativeButtons[i]) {
            held |= 1 << i;
        }
        if (gPlayer1Controller->buttonPressed & nativeButtons[i]) {
            pressed |= 1 << i;
        }
    }
    if (gPlayer1Controller->rawStickX < -60) {
        stick |= OM_LEFT;
    } else if (gPlayer1Controller->rawStickX > 60) {
        stick |= OM_RIGHT;
    }
    if (gPlayer1Controller->rawStickY < -60) {
        stick |= OM_DOWN;
    } else if (gPlayer1Controller->rawStickY > 60) {
        stick |= OM_UP;
    }
    return game_options_menu_step(gGlobalTimer, held, pressed, stick);
}

static void render_version(void) {
    gDPSetEnvColor(gDisplayListHead++, OPTIONS_HELP_GRAY, OPTIONS_HELP_GRAY, OPTIONS_HELP_GRAY,
                   gDialogTextAlpha);
    player_stats_menu_text_right_aligned(OPTIONS_RIGHT_X, 9, "v" GAME_OPTIONS_VERSION_TEXT);
    gDPSetEnvColor(gDisplayListHead++, 255, 255, 255, gDialogTextAlpha);
}

static void render_warning(void) {
    s32 debug = gOptionsMenu.warningId == GO_DEBUG_MODE;
    player_stats_menu_text(24, 214, debug ? "Enable debug mode?" : "Enable cheats?");
    if (debug) {
        player_stats_menu_text(24, 181, "While enabled, press D-pad Up + L.");
        player_stats_menu_text(24, 157, "Records and statistics are not");
        player_stats_menu_text(24, 143, "available while in debug mode.");
        player_stats_menu_text(24, 119, "Secrets stay blocked until restart.");
    } else {
        player_stats_menu_text(24, 181, "Records and statistics are not");
        player_stats_menu_text(24, 167, "available while using cheats.");
        player_stats_menu_text(24, 143, "Secrets stay blocked until restart.");
    }
    player_stats_menu_text(24, 31, "Release A, then hold A for 5.0 seconds.");
    player_stats_menu_text(24, 17, "B: Cancel");
    char progress[] = "Holding: 0.0 of 5 seconds";
    u32 frames = game_options_confirmation_progress();
    u32 tenths = frames * 50 / game_options_confirmation_duration();
    progress[9] = '0' + tenths / 10;
    progress[11] = '0' + tenths % 10;
    player_stats_menu_text(138, 17, progress);
}

void game_options_menu_render(void) {
    static const char *const categories[GO_CATEGORY_COUNT] = {
        [GO_SETTINGS] = "Settings",         [GO_CONTROLS] = "Controls",
        [GO_KEYBOARD] = "Keyboard",         [GO_AUDIO] = "Audio",
        [GO_PRESENTATION] = "Presentation", [GO_ACCESSIBILITY] = "Accessibility",
        [GO_GAMEPLAY] = "Gameplay",         [GO_CHEATS] = "Cheats",
    };
    gSPDisplayList(gDisplayListHead++, dl_ia_text_begin);
    gDPSetEnvColor(gDisplayListHead++, 255, 255, 255, gDialogTextAlpha);
    if (gOptionsMenu.warning) {
        render_warning();
    } else {
        player_stats_menu_text(24, 214, categories[gOptionsMenu.category]);
        s32 compactPage = gOptionsMenu.category == GO_KEYBOARD || gOptionsMenu.category == GO_AUDIO;
        s32 rows = compactPage ? 5 : OPTIONS_ROWS;
        s32 page = gOptionsMenu.selected / rows;
        s32 first = page * rows;
        if (gOptionsMenu.count > 0) {
            char pageText[16];
            s32 pageCount = (gOptionsMenu.count + rows - 1) / rows;
            sprintf(pageText, "Page %d/%d", page + 1, pageCount);
            player_stats_menu_text_right_aligned(OPTIONS_RIGHT_X, 192, pageText);
        }
        for (s32 row = 0; row < rows && first + row < gOptionsMenu.count; row++) {
            enum GameOptionId id = gOptionsMenu.ids[first + row];
            s32 selected = first + row == gOptionsMenu.selected;
            s32 disabled = id == GO_HELD_TWIRL && !game_options_get(GO_TWIRLS);
            s16 y = compactPage ? 183 - row * 28 : 179 - row * 36;
            s16 valueY = y - (compactPage ? 14 : 16);
            char value[32];
            game_options_menu_value(id, value);
            if (disabled) {
                gDPSetEnvColor(gDisplayListHead++, 140, 140, 140, gDialogTextAlpha);
            } else if (selected) {
                gDPSetEnvColor(gDisplayListHead++, 255, 225, 96, gDialogTextAlpha);
            } else {
                gDPSetEnvColor(gDisplayListHead++, 255, 255, 255, gDialogTextAlpha);
            }
            player_stats_menu_text(24, y, gGameOptionDefinitions[id].label);
            player_stats_menu_text(40, valueY, disabled ? "Unavailable" : value);
            if (id == GO_CONTROLLER_NUMBERS && !game_options_get(GO_CONTROLLER_DISPLAY)) {
                player_stats_menu_text(68, valueY, "Only with controller display.");
            }
            if (selected) {
                player_stats_menu_text(14, y, "*");
            }
        }
        gDPSetEnvColor(gDisplayListHead++, OPTIONS_HELP_GRAY, OPTIONS_HELP_GRAY, OPTIONS_HELP_GRAY,
                       gDialogTextAlpha);
        enum GameOptionId selectedId = gOptionsMenu.ids[gOptionsMenu.selected];
        if (selectedId == GO_CAMERA_STICK) {
            static const char *const help[] = {
                "Uses an available GameCube C-stick.",
                "Uses the stick on controller port 2.",
                "Disables analogue camera input.",
            };
            player_stats_menu_text(
                24, 43, help[game_options_get(GO_CAMERA_STICK) - GAME_OPTIONS_CAMERA_STICK_GAMECUBE]);
        } else if (selectedId == GO_IGNORE_C_STICK_BUTTONS) {
            player_stats_menu_text(24, 43, "Ignores C buttons with a camera stick active.");
        } else if (selectedId == GO_CAMERA_STICK_R_SHORTCUTS) {
            player_stats_menu_text(24, 43, "Hold R to use the camera stick as C buttons.");
        } else if (selectedId == GO_BADGE_ELIGIBILITY) {
            player_stats_menu_text(24, 43, "Shows eligible badges for the current mission.");
        } else if (selectedId == GO_INVERT_BADGE_VISIBILITY) {
            player_stats_menu_text(24, 43, "Shows only ineligible badges when enabled.");
        } else if (selectedId == GO_STAR_SELECT_BADGES) {
            player_stats_menu_text(24, 43, "Requires Badge eligibility HUD.");
        } else if (game_options_get(GO_KEYBOARD_MODE)
                   && (selectedId == GO_DEADZONE || selectedId == GO_CAMERA_DEADZONE
                       || selectedId == GO_MOVEMENT_FULL_INPUT || selectedId == GO_CAMERA_FULL_INPUT)) {
            player_stats_menu_text(24, 43, "Ignored while Keyboard mode is on.");
        } else if (selectedId == GO_MOVEMENT_FULL_INPUT || selectedId == GO_CAMERA_FULL_INPUT) {
            player_stats_menu_text(24, 43, "Raw stick value for full input on one axis.");
        } else if (selectedId == GO_MOVEMENT_GATE_NOTCHES) {
            player_stats_menu_text(24, 43, "Snaps near eight directions at high tilt.");
        } else if (selectedId == GO_KEYBOARD_MODE) {
            player_stats_menu_text(24, 43, "Snaps Mario's movement to eight directions.");
        } else if (selectedId == GO_KEYBOARD_CLUTCH) {
            player_stats_menu_text(24, 43, "Hold the toggle button to use the preset.");
        } else if (selectedId == GO_KEYBOARD_DPAD_SPEED && game_options_get(GO_DEBUG_MODE)
                   && game_options_get(GO_FREE_MOVE)) {
            player_stats_menu_text(24, 43, "Ignored in debug mode when flying or in menu.");
        } else if ((selectedId != GO_BOWSER_FIGHTS || game_options_get(GO_CHEATS_ENABLED))
                   && game_options_requires_restart(selectedId)
                   && game_options_get(selectedId)
                          != game_options_get_file(gOptionsMenu.file, selectedId)) {
            player_stats_menu_text(24, 43, "Change applies on course restart.");
        }
        gDPSetEnvColor(gDisplayListHead++, 255, 255, 255, gDialogTextAlpha);
        player_stats_menu_text(24, 25, "L-R: Category  Z: Default  B: Back");
        player_stats_menu_text(24, 9, "Up-Down: Select    Left-Right: Change");
    }
    render_version();
    gSPDisplayList(gDisplayListHead++, dl_ia_text_end);
}
