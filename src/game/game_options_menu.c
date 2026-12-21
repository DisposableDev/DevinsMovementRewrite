#include "game_options_menu.h"
#include "game_timing.h"
#include "main.h"
#include "rumble_init.h"
#include "save_file.h"
#include "config/config_menu.h"

#include <string.h>

#define OPTIONS_MENU_DIRECTIONS (OM_UP | OM_DOWN | OM_LEFT | OM_RIGHT)

struct GameOptionsMenuState gOptionsMenu;

// Display order is independent of the saved option IDs.
static const u8 sOptionsMenuOrder[] = {
    // Controls
    GO_CONTROLLER,
    GO_PAUSE_DISCONNECT,
    GO_SWAP_LR,
    GO_RUMBLE,
    GO_DEADZONE,
    GO_MOVEMENT_FULL_INPUT,
    GO_MOVEMENT_GATE_NOTCHES,
    GO_REQUIRE_BACKWARD_STICK,
    GO_CAMERA_SPEED,
    GO_CAMERA_CUSTOM,
    GO_CAMERA_INVERT_X,
    GO_CAMERA_INVERT_Y,
    GO_CAMERA_STICK,
    GO_CAMERA_DEADZONE,
    GO_CAMERA_FULL_INPUT,
    GO_IGNORE_C_STICK_BUTTONS,
    GO_CAMERA_STICK_R_SHORTCUTS,

    // Keyboard
    GO_KEYBOARD_MODE,
    GO_KEYBOARD_TOGGLE_SPEED,
    GO_KEYBOARD_TOGGLE_BUTTON,
    GO_KEYBOARD_CLUTCH,
    GO_KEYBOARD_DPAD_SPEED,

    // Audio
    GO_MASTER_VOLUME,
    GO_MUSIC_VOLUME,
    GO_SFX_VOLUME,
    GO_VOICE_VOLUME,
    GO_SOUND_OUTPUT,
    GO_AUDIO_BALANCE,
    GO_AUDIO_RANGE,
    GO_PAUSE_MUSIC,
    GO_HEALTH_WARNING,

    // Presentation
    GO_ASPECT_RATIO,
    GO_HUD,
    GO_HUD_WIDE,
    GO_REMOVE_HUD_OVERSCAN,
    GO_FRONT_SHADOW,
    GO_INPUT_DISPLAY,
    GO_CONTROLLER_DISPLAY,
    GO_CONTROLLER_NUMBERS,
    GO_DISPLAY_FPS,
    GO_COURSE_TIMER,
    GO_SESSION_TIMER,
    GO_BADGE_ELIGIBILITY,
    GO_INVERT_BADGE_VISIBILITY,
    GO_STAR_SELECT_BADGES,

    // Accessibility
    GO_OPTIONS_MENU_NAVIGATION,
    GO_INGAME_MENU_NAVIGATION,
    GO_MENU_STICK_RELEASE,
    GO_PAUSED_CAMERA,
    GO_DEBOUNCE,
    GO_MIN_HOLD,
    GO_BOWSER_HOLD_SPIN,
    GO_CAMERA_SHAKE,
    GO_FLASHING,
    GO_DISABLE_NEW_BROTHER_TEXT,

    // Gameplay
    GO_TWIRLS,
    GO_HELD_TWIRL,
    GO_DAB,
    GO_DIZZINESS,
    GO_PASSIVE_HEAL,
    GO_SOAKED,
    GO_SHALLOW_WATER_DROWNING,
    GO_MARIO_SILHOUETTE,
    GO_SWITCHES,
    GO_WING_CAP,
    GO_METAL_CAP,
    GO_VANISH_CAP,
    GO_CANNON_ANGLES,
    GO_BOWSER_THROW,

    // Cheats
    GO_CHEATS_ENABLED,
    GO_DEBUG_MODE,
    GO_FREE_MOVE,
    GO_NO_SPEED_LIMIT,
    GO_INFINITE_HEALTH,
    GO_FALL_DAMAGE,
    GO_KNOCKBACK,
    GO_BOWSER_FIGHTS,
    GO_CAP_LOSS,
    GO_FORCE_WING_CAP,
    GO_FORCE_METAL_CAP,
    GO_FORCE_VANISH_CAP,
    GO_IGNORE_SLIPPERY,
    GO_IGNORE_SAND,
    GO_IGNORE_WIND,
    GO_IGNORE_CURRENTS,
    GO_PERMANENT_SOAKED,
    GO_KEEP_SHELL,
    GO_DISABLE_PLATFORM_INERTIA,

    // Reserved entries
    GO_RESERVED_PROMPTS,
    GO_BEST_TIMES,
    GO_DEBOUNCE_FRAMES,
    GO_MIN_HOLD_FRAMES,
};

_Static_assert(sizeof(sOptionsMenuOrder) == GO_COUNT, "Keep the menu order complete");

static void collect_options(void) {
    gOptionsMenu.count = 0;
    for (s32 row = 0; row < GO_COUNT; row++) {
        enum GameOptionId id = sOptionsMenuOrder[row];
        if (gGameOptionDefinitions[id].label == NULL
            || gGameOptionDefinitions[id].category != gOptionsMenu.category
            || (id == GO_CAMERA_CUSTOM && game_options_get(GO_CAMERA_SPEED) != 5)
            || (id == GO_DISABLE_NEW_BROTHER_TEXT && !save_file_is_new_brother(gOptionsMenu.file))) {
            continue;
        }
        gOptionsMenu.ids[gOptionsMenu.count++] = id;
    }
    if (gOptionsMenu.selected >= gOptionsMenu.count) {
        gOptionsMenu.selected = gOptionsMenu.count ? gOptionsMenu.count - 1 : 0;
    }
}

void game_options_menu_open(void) {
    s32 file = game_options_active_file();
    u32 fileSelectionSerial = game_options_file_selection_serial();
    u8 category = GO_CONTROLS;
    u8 selected = 0;
    enum GameOptionId selectedId = GO_COUNT;
    if (gOptionsMenu.file == file && gOptionsMenu.fileSelectionSerial == fileSelectionSerial
        && gOptionsMenu.count && gOptionsMenu.category > GO_SETTINGS
        && gOptionsMenu.category < GO_CATEGORY_COUNT && gOptionsMenu.selected < gOptionsMenu.count) {
        category = gOptionsMenu.category;
        selected = gOptionsMenu.selected;
        selectedId = gOptionsMenu.ids[selected];
    }
    memset(&gOptionsMenu, 0, sizeof(gOptionsMenu));
    gOptionsMenu.open = 1;
    gOptionsMenu.category = category;
    gOptionsMenu.selected = selected;
    gOptionsMenu.file = file;
    gOptionsMenu.fileSelectionSerial = fileSelectionSerial;
    game_options_confirmation_cancel();
    collect_options();
    for (s32 i = 0; i < gOptionsMenu.count; i++) {
        if (gOptionsMenu.ids[i] == selectedId) {
            gOptionsMenu.selected = i;
            break;
        }
    }
}

void game_options_menu_close(void) {
    game_options_confirmation_cancel();
    gOptionsMenu.open = 0;
    gOptionsMenu.warning = 0;
    gOptionsMenu.saveFailed = !game_options_save(gOptionsMenu.file);
    if (!game_timing_checkpoint(gOptionsMenu.file)) {
        gOptionsMenu.saveFailed = 1;
    }
}

static s32 setting_enabled(enum GameOptionId id) {
    return id != GO_HELD_TWIRL || game_options_get(GO_TWIRLS);
}

static void request_value_change(enum GameOptionId id, s32 value) {
    if ((id == GO_CHEATS_ENABLED || id == GO_DEBUG_MODE) && value != 0 && !game_options_get(id)) {
        if (game_options_confirmation_begin(id, gPal50)) {
            gOptionsMenu.warning = 1;
            gOptionsMenu.warningId = id;
        }
    } else {
        s32 preview = id == GO_RUMBLE && game_options_get(GO_RUMBLE) != value;
        if (game_options_set(id, value) && preview) {
            preview_rumble_setting();
        }
    }
    collect_options();
}

static void change_value(enum GameOptionId id, s32 delta) {
    const struct GameOptionDefinition *definition = &gGameOptionDefinitions[id];
    s32 value = game_options_get_file(game_options_active_file(), id);
    if (!setting_enabled(id) || definition->kind == GO_ACTION) {
        return;
    }
    if (id == GO_RUMBLE) {
        // Display strongest to weakest while preserving existing saved values.
        static const u8 order[] = { 2, 1, 3, 0 };
        for (s32 i = 0; i < 4; i++) {
            if (order[i] == value) {
                value = order[(i + delta + 4) % 4];
                break;
            }
        }
    } else {
        s32 minimum, maximum;
        game_options_value_bounds(id, &minimum, &maximum);
        do {
            value += delta * definition->step;
            if (value < minimum) {
                value = maximum;
            } else if (value > maximum) {
                value = minimum;
            }
        } while (id == GO_CONTROLLER && !game_options_controller_available(value));
    }
    request_value_change(id, value);
}

// Consume direction holds once per menu sample and emit fresh or repeated steps.
static u8 sample_navigation_step(u32 frame, u16 held, u8 stickDirection) {
    u8 pad = game_options_menu_dpad(held & OPTIONS_MENU_DIRECTIONS, GO_OPTIONS_MENU_NAVIGATION);
    u8 allowed = game_options_menu_direction(
        pad | (game_options_get(GO_OPTIONS_MENU_NAVIGATION) == 1 ? 0 : stickDirection),
        &gOptionsMenu.heldDirection);
    u8 stick = game_options_menu_stick(stickDirection, &gOptionsMenu.stickDirection,
                                       GO_OPTIONS_MENU_NAVIGATION);
    u8 direction = (pad | stick) & allowed;
    if (direction != gOptionsMenu.direction) {
        gOptionsMenu.direction = direction;
        gOptionsMenu.directionStart = frame;
        return direction;
    }
    if (direction) {
        u32 elapsed = frame - gOptionsMenu.directionStart;
        if (elapsed >= MENU_SCROLL_REPEAT_DELAY_FRAMES
            && (elapsed - MENU_SCROLL_REPEAT_DELAY_FRAMES) % MENU_SCROLL_REPEAT_INTERVAL_FRAMES == 0) {
            return direction;
        }
    }
    return 0;
}

s32 game_options_menu_step(u32 frame, u16 held, u16 pressed, u8 stickDirection) {
    if (!gOptionsMenu.open) {
        return 0;
    }
    if (gOptionsMenu.file != game_options_active_file()
        || gOptionsMenu.fileSelectionSerial != game_options_file_selection_serial()) {
        game_options_confirmation_cancel();
        gOptionsMenu.open = 0;
        return 1;
    }
    if (gOptionsMenu.sampled && gOptionsMenu.frame == frame) {
        return 0;
    }
    gOptionsMenu.frame = frame;
    if (!gOptionsMenu.sampled) {
        gOptionsMenu.sampled = 1;
        gOptionsMenu.stickDirection = stickDirection ? GO_MENU_WAIT_FOR_NEUTRAL : 0;
        gOptionsMenu.direction = game_options_menu_direction(
            game_options_menu_dpad(held & OPTIONS_MENU_DIRECTIONS, GO_OPTIONS_MENU_NAVIGATION)
                | (game_options_get(GO_OPTIONS_MENU_NAVIGATION) == 1 ? 0 : stickDirection),
            &gOptionsMenu.heldDirection);
        gOptionsMenu.directionStart = frame;
        return 0;
    }
    if (gOptionsMenu.warning) {
        // Track holds while the warning owns input so exiting cannot fabricate a fresh stick choice.
        sample_navigation_step(frame, held, stickDirection);
        s32 cancelled = (pressed & OM_CANCEL) != 0;
        if (game_options_confirmation_update(frame, held & OM_CONFIRM, cancelled) || cancelled) {
            gOptionsMenu.warning = 0;
            gOptionsMenu.direction = 0;
        }
        return 0;
    }
    if (pressed & OM_CANCEL) {
        game_options_menu_close();
        return 1;
    }
    if ((pressed & (OM_PREVIOUS | OM_NEXT)) == OM_PREVIOUS
        || (pressed & (OM_PREVIOUS | OM_NEXT)) == OM_NEXT) {
        s32 category = gOptionsMenu.category;
        do {
            category =
                (category + ((pressed & OM_NEXT) ? 1 : GO_CATEGORY_COUNT - 1)) % GO_CATEGORY_COUNT;
        } while (category == GO_SETTINGS);
        gOptionsMenu.category = category;
        gOptionsMenu.selected = 0;
        gOptionsMenu.direction = 0;
        collect_options();
        return 0;
    }

    u8 step = sample_navigation_step(frame, held, stickDirection);
    if (!gOptionsMenu.count) {
        return 0;
    }
    if (pressed & OM_RESET) {
        enum GameOptionId id = gOptionsMenu.ids[gOptionsMenu.selected];
        const struct GameOptionDefinition *definition = &gGameOptionDefinitions[id];
        if (definition->kind != GO_ACTION) {
            s32 minimum, maximum;
            game_options_value_bounds(id, &minimum, &maximum);
            s32 value = definition->defaultValue;
            if (value < minimum) {
                value = minimum;
            } else if (value > maximum) {
                value = maximum;
            }
            request_value_change(id, value);
        }
    } else if (step & (OM_UP | OM_DOWN)) {
        s32 selected = gOptionsMenu.selected + ((step & OM_DOWN) ? 1 : -1);
        gOptionsMenu.selected = (selected + gOptionsMenu.count) % gOptionsMenu.count;
    } else if (step & (OM_LEFT | OM_RIGHT)) {
        change_value(gOptionsMenu.ids[gOptionsMenu.selected], (step & OM_RIGHT) ? 1 : -1);
    }
    return 0;
}

static char *unsigned_text(char *output, u32 value) {
    char digits[10];
    s32 count = 0;
    do {
        digits[count++] = '0' + value % 10;
        value /= 10;
    } while (value);
    while (count) {
        *output++ = digits[--count];
    }
    *output = '\0';
    return output;
}

static void copy_value_text(char *output, const char *text) {
    memcpy(output, text, strlen(text) + 1);
}

void game_options_menu_value(enum GameOptionId id, char output[32]) {
    static const char *const camera[] = {
        "Very slow", "Slow", "Medium", "Fast", "Very fast", "Custom"
    };
    static const char *const cameraStick[] = { "GameCube", "Port 2", "Off" };
    static const char *const rumble[] = { "Off", "Lower", "Default", "Lowest" };
    static const char *const controllers[] = { "Automatic", "Port 1", "Port 2", "Port 3", "Port 4" };
    static const char *const hud[] = { "Always", "Automatic", "Hidden" };
    static const char *const pause[] = { "Normal", "Quiet", "Silent" };
    static const char *const navigation[] = { "Stick", "D-pad", "Both" };
    static const char *const keyboardButton[] = { "D-Pad Left", "D-Pad Right" };
    static const char *const keyboardSpeed[] = { "80% stick", "30% stick", "20% stick", "None" };
    static const char *const shake[] = { "On", "Off" };
    static const char *const silhouettes[] = { "Off", "On", "Props off", "Mario off" };
    if (id < 0 || id >= GO_COUNT) {
        output[0] = '\0';
        return;
    }
    const char *text = NULL;
    u8 value = game_options_get_file(game_options_active_file(), id);
    switch (id) {
        case GO_CAMERA_SPEED:
            text = camera[value];
            break;
        case GO_CAMERA_STICK:
            text = cameraStick[value - GAME_OPTIONS_CAMERA_STICK_GAMECUBE];
            break;
        case GO_MOVEMENT_GATE_NOTCHES:
            if (value == 0) {
                text = "Off";
            }
            break;
        case GO_FRONT_SHADOW:
            if (value == FRONT_SHADOW_OFF) {
                text = "Off";
            } else {
                text = value == FRONT_SHADOW_ALWAYS ? "Always" : "Swim / Fly";
            }
            break;
        case GO_RUMBLE:
            text = rumble[value];
            break;
        case GO_CONTROLLER:
            text = controllers[value];
            break;
        case GO_HUD:
            text = hud[value];
            break;
        case GO_PAUSE_MUSIC:
            text = pause[value];
            break;
        case GO_OPTIONS_MENU_NAVIGATION:
        case GO_INGAME_MENU_NAVIGATION:
            text = navigation[value];
            break;
        case GO_KEYBOARD_TOGGLE_BUTTON:
            text = keyboardButton[value];
            break;
        case GO_KEYBOARD_TOGGLE_SPEED:
            text = keyboardSpeed[value];
            break;
        case GO_CAMERA_SHAKE:
            text = shake[value];
            break;
        case GO_MARIO_SILHOUETTE:
            text = silhouettes[value];
            break;
        case GO_CAMERA_INVERT_X:
        case GO_CAMERA_INVERT_Y:
            text = value ? "Inverted" : "Normal";
            break;
        case GO_SOUND_OUTPUT:
            text = value ? "Mono" : "Stereo";
            break;
        case GO_CONTROLLER_DISPLAY:
            if (value == 2) {
                text = "Mini";
            } else if (value) {
                text = "Max";
            } else {
                text = "Off";
            }
            break;
        case GO_ASPECT_RATIO:
            text = value ? "Widescreen" : "4:3";
            break;
        case GO_HUD_WIDE:
            text = value ? "Screen edges" : "Near centre";
            break;
        case GO_BOWSER_HOLD_SPIN:
            text = value ? "Hold analogue stick" : "Off";
            break;
        case GO_FLASHING:
            text = value ? "Reduced" : "Normal";
            break;
        case GO_SWITCHES:
        case GO_WING_CAP:
        case GO_METAL_CAP:
        case GO_VANISH_CAP:
        case GO_BOWSER_FIGHTS:
        case GO_CANNON_ANGLES:
            text = value ? "Original" : "Current";
            break;
        default:
            break;
    }
    if (text != NULL) {
        copy_value_text(output, text);
    } else if (id == GO_CAMERA_CUSTOM) {
        char *end = unsigned_text(output, value / 2);
        copy_value_text(end, value % 2 ? ".5" : ".0");
    } else if (id == GO_AUDIO_BALANCE) {
        if (value == 10) {
            copy_value_text(output, "Centre");
        } else {
            copy_value_text(output, value < 10 ? "Left " : "Right ");
            unsigned_text(output + strlen(output), (value < 10 ? 10 - value : value - 10) * 10);
        }
    } else if (gGameOptionDefinitions[id].kind == GO_NUMBER) {
        char *end = unsigned_text(output, value);
        if (id >= GO_MASTER_VOLUME && id <= GO_VOICE_VOLUME) {
            copy_value_text(end, "%");
        } else if (id == GO_DEBOUNCE || id == GO_MIN_HOLD) {
            copy_value_text(end, " frames");
        } else if (id == GO_MOVEMENT_GATE_NOTCHES) {
            copy_value_text(end, " deg");
        }
    } else {
        copy_value_text(output, value ? "On" : "Off");
    }
}
