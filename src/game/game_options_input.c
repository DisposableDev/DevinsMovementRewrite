#include "game_options_input.h"

#include <ultra64.h>
#include <string.h>
#include "game_init.h"
#include "game_options.h"

#define KEYBOARD_SPEED_STEP 10
#define MOVEMENT_GATE_MIN_MAGNITUDE (64.0f * 0.9f)
#define CAMERA_STICK_C_THRESHOLD 32.0f
#define CAMERA_STICK_DIAGONAL_RATIO 0.70020754f // tan(35 degrees)

struct KeyboardInputState {
    s32 port;
    u16 directions;
    u8 speed;
    u8 toggled;
};

struct OptionsInputState {
    s32 port;
    u16 blocked;
    u16 accepted;
    u16 ready;
    u16 carryHeld;
    u8 held[16];
    u8 released[16];
};

// These preferences form the input context; changing one clears pending holds.
struct OptionsInputSettings {
    u8 controller; // Saved selection: 0 is Automatic, otherwise port + 1.
    u8 debounceFrames;
    u8 minimumHoldFrames;
    u8 swapLR;
};

static struct OptionsInputState sInputs[MAX_NUM_PLAYERS];
static struct KeyboardInputState sKeyboard[MAX_NUM_PLAYERS];
static s32 sFile;
static s32 sMenu;
static s32 sDemo;
static s32 sCameraStickConsumesR;
static s32 sCameraStickMapsCButtons;
static u16 sKeyboardSpeedButtons;
static s32 sPrimary;
static s32 sStartPort;
static u8 sStartReleased;
static u8 sStartClaim;
static s32 sConnected;
static s32 sDisconnect;
static struct OptionsInputSettings sSettings;

enum KeyboardScan { KEYBOARD_SCAN_BOOT, KEYBOARD_SCAN_MENU, KEYBOARD_SCAN_OFF };
static enum KeyboardScan sKeyboardScan;
static struct KeyboardEvidence {
    s32 port;
    s16 x, y;
    u8 horizontal, vertical, diagonal;
    u8 movingFrames;
    u8 analog;
    u8 candidate, watchRelease;
} sKeyboardEvidence;

// Observe raw axes before menu D-pad conversion. The ROM sees stick values, not key events.
static void observe_file_select_stick(s32 port, s32 x, s32 y) {
    struct KeyboardEvidence *e = &sKeyboardEvidence;
    if (port < 0 || e->port != port) {
        *e = (struct KeyboardEvidence){ .port = port };
    }
    if (port < 0 || e->analog) {
        return;
    }
    s32 ax = __builtin_abs(x);
    s32 ay = __builtin_abs(y);
    // Ignore resting drift before the first movement. Keep stricter ramp checks afterward.
    s32 neutral = e->movingFrames ? 1 : 6;
    if (ax <= neutral && ay <= neutral) {
        e->watchRelease = FALSE;
        e->x = e->y = 0;
        return;
    }

    // Each binding produces a fixed strength. Diagonals may be normalized and
    // opposite directions may differ by one unit due to signed rounding.
    s32 diagonal = ax && ay;
    s32 strength = ax > ay ? ax : ay;
    u8 *peak;
    s32 tooStrong;
    if (diagonal) {
        // A normalized diagonal cannot exceed either full axis.
        peak = &e->diagonal;
        tooStrong = (e->horizontal && strength > e->horizontal + 1)
                    || (e->vertical && strength > e->vertical + 1);
    } else {
        peak = ax ? &e->horizontal : &e->vertical;
        tooStrong = e->diagonal > strength + 1;
    }
    if (tooStrong || strength < (diagonal ? 28 : 40) || (diagonal && __builtin_abs(ax - ay) > 1)
        || (*peak && __builtin_abs(strength - *peak) > 1)
        || ((x != e->x || y != e->y) && __builtin_abs(x - e->x) <= 1 && __builtin_abs(y - e->y) <= 1)) {
        // Do not forget a ramp or jitter just because a later movement hits the gate.
        if (e->watchRelease) {
            e->candidate = FALSE;
        }
        e->analog = TRUE;
        return;
    }
    if (!*peak) {
        *peak = strength;
    }
    e->x = x;
    e->y = y;
    if (e->movingFrames < 2) {
        e->movingFrames++;
    }
}

void game_options_keyboard_note_click(void) {
    struct KeyboardEvidence *e = &sKeyboardEvidence;
    // Follow a held stick through release, but ignore later motion during the file animation.
    e->candidate = !e->analog && e->movingFrames >= 2;
    e->watchRelease = e->candidate && (e->x || e->y);
}

void game_options_keyboard_begin_file_select(void) {
    if (sKeyboardScan != KEYBOARD_SCAN_BOOT) {
        sKeyboardEvidence = (struct KeyboardEvidence){ .port = -1 };
    }
    sKeyboardScan = KEYBOARD_SCAN_MENU;
}

s32 game_options_keyboard_finish(void) {
    sKeyboardScan = KEYBOARD_SCAN_OFF;
    return sKeyboardEvidence.candidate;
}

void game_options_input_init(void) {
    sKeyboardScan = KEYBOARD_SCAN_BOOT;
    sKeyboardEvidence = (struct KeyboardEvidence){ .port = -1 };
    sCameraStickConsumesR = FALSE;
    sCameraStickMapsCButtons = FALSE;
    sKeyboardSpeedButtons = 0;
    memset(sInputs, 0, sizeof(sInputs));
    memset(sKeyboard, 0, sizeof(sKeyboard));
    for (s32 i = 0; i < MAX_NUM_PLAYERS; i++) {
        sInputs[i].port = -2;
    }
    sFile = -2;
    sMenu = sDemo = -1;
    sPrimary = sStartPort = -1;
    sStartReleased = sStartClaim = 0;
    sConnected = sDisconnect = 0;
    memset(&sSettings, 0, sizeof(sSettings));
}

static s32 first_connected(u8 bits) {
    for (s32 port = 0; port < MAXCONTROLLERS; port++) {
        if (bits & (1 << port)) {
            return port;
        }
    }
    return -1;
}

static void link_controller(struct Controller *controller, s32 port) {
    controller->port = port;
    controller->controllerData = port >= 0 ? &gControllerPads[port] : NULL;
    controller->statusData = port >= 0 ? &gControllerStatuses[port] : NULL;
}

static s32 port_has_controller_type(s32 port, u16 mask, u16 type) {
    return port >= 0 && gControllerPads[port].errno == 0 && gControllerStatuses[port].error == 0
           && (gControllerStatuses[port].type & mask) == type;
}

static s32 camera_gamecube_port(s32 primary, s32 mode) {
    if (mode != GAME_OPTIONS_CAMERA_STICK_GAMECUBE) {
        return -1;
    }
    if (port_has_controller_type(primary, CONT_CONSOLE_MASK, CONT_CONSOLE_GCN)) {
        return primary;
    }
    for (s32 port = 0; port < MAXCONTROLLERS; port++) {
        if (port_has_controller_type(port, CONT_CONSOLE_MASK, CONT_CONSOLE_GCN)) {
            return port;
        }
    }
    return -1;
}

static s32 primary_controller_port(u8 controller, s32 first, s32 demo) {
    if (controller != 0) {
        return controller - 1;
    }
    return sStartPort >= 0 && !demo ? sStartPort : first;
}

s32 game_options_input_has_gamecube(void) {
    // During file opening the linked pad still belongs to the previous file.
    // Resolve the new selection without consuming a second input sample.
    s32 first = first_connected(gControllerBits);
    s32 port = primary_controller_port(game_options_get(GO_CONTROLLER), first, FALSE);
    if (port >= 0 && !(gControllerBits & (1 << port))) {
        port = first;
    }
    return port_has_controller_type(port, CONT_CONSOLE_MASK, CONT_CONSOLE_GCN);
}

static s32 camera_stick_port(s32 primary, s32 mode) {
    if (mode == GAME_OPTIONS_CAMERA_STICK_PORT_2) {
        s32 available =
            primary != 1
            && port_has_controller_type(1, CONT_CONSOLE_MASK | CONT_TYPE_MASK, CONT_TYPE_NORMAL);
        return available ? 1 : -1;
    }
    return camera_gamecube_port(primary, mode);
}

s32 game_options_input_camera_sample(struct Controller *stick) {
    s32 primary = gControllers[0].port;
    s32 mode = game_options_get(GO_CAMERA_STICK);

    if (sDemo != FALSE || primary < 0) {
        return FALSE;
    }
    s32 port = camera_stick_port(primary, mode);
    if (port < 0) {
        return FALSE;
    }
    if (mode == GAME_OPTIONS_CAMERA_STICK_PORT_2) {
        stick->rawStickX = gControllerPads[port].stick_x;
        stick->rawStickY = gControllerPads[port].stick_y;
    } else {
        stick->rawStickX = gControllerPads[port].c_stick_x;
        stick->rawStickY = gControllerPads[port].c_stick_y;
    }
    s32 keyboardMode = game_options_get(GO_KEYBOARD_MODE);
    s32 deadzone = keyboardMode ? KEYBOARD_STICK_DEADZONE : game_options_get(GO_CAMERA_DEADZONE);
    s32 fullInput = keyboardMode ? KEYBOARD_STICK_FULL_INPUT : game_options_get(GO_CAMERA_FULL_INPUT);
    adjust_analog_stick_range(stick, deadzone, fullInput);
    return TRUE;
}

s32 game_options_input_camera_stick(f32 *x, f32 *y) {
    struct Controller stick;
    if (!game_options_input_camera_sample(&stick)) {
        *x = *y = 0.0f;
        return FALSE;
    }
    *x = stick.stickX;
    *y = stick.stickY;
    return TRUE;
}

s32 game_options_input_camera_stick_consumes_r(void) {
    return sCameraStickConsumesR;
}

u16 game_options_input_keyboard_speed_buttons(void) {
    return sKeyboardSpeedButtons;
}

u16 game_options_input_display_buttons(u16 physicalButtons) {
    const u16 cButtons = U_CBUTTONS | D_CBUTTONS | L_CBUTTONS | R_CBUTTONS;
    if (sCameraStickMapsCButtons) {
        return (physicalButtons & ~cButtons) | (gControllers[0].buttonDown & cButtons);
    }
    return physicalButtons;
}

void game_options_input_select(s32 menu, s32 demo) {
    u8 bits = 0;
    u8 starts = 0;
    struct OptionsInputSettings settings = {
        .controller = game_options_get(GO_CONTROLLER),
        .debounceFrames = game_options_get(GO_DEBOUNCE),
        .minimumHoldFrames = game_options_get(GO_MIN_HOLD),
        .swapLR = game_options_get(GO_SWAP_LR),
    };
    s32 file = game_options_active_file();
    s32 contextChanged = file != sFile || demo != sDemo || settings.controller != sSettings.controller
                         || settings.debounceFrames != sSettings.debounceFrames
                         || settings.minimumHoldFrames != sSettings.minimumHoldFrames
                         || settings.swapLR != sSettings.swapLR;
    s32 changed = contextChanged || menu != sMenu;
    for (s32 port = 0; port < MAXCONTROLLERS; port++) {
        if (gControllerPads[port].errno == 0) {
            bits |= 1 << port;
            if (file < 0 && !demo && (gControllerPads[port].button & START_BUTTON)) {
                starts |= 1 << port;
            }
        }
    }
    gControllerBits = bits;
    game_options_set_connected_controllers(bits);
    s32 first = first_connected(bits);
    if (!demo && settings.controller && !(bits & (1 << (settings.controller - 1)))) {
        // Follow a connected pad instead of retaining an unavailable explicit port.
        // The physical port change still quarantines held input below.
        settings.controller = first + 1;
        game_options_set(GO_CONTROLLER, settings.controller);
    }
    // Only a fresh Start during startup can claim Automatic. Never switch on gameplay input.
    if (sStartPort >= 0 && !(bits & (1 << sStartPort))) {
        sStartPort = -1;
    }
    u8 pressed = starts & sStartReleased;
    sStartReleased = file < 0 && !demo ? bits & ~starts : 0;
    sStartClaim = FALSE;
    if (pressed && !settings.controller && sKeyboardScan != KEYBOARD_SCAN_OFF) {
        sStartPort = first_connected(pressed);
        sStartClaim = sStartPort != sPrimary;
    }
    s32 primary = primary_controller_port(settings.controller, first, demo);
    s32 connected = primary >= 0 && (bits & (1 << primary));
    u16 carryHeld = 0;
    if (changed && !contextChanged && !demo && connected && sInputs[0].port == primary) {
        u16 accepted = gControllers[0].buttonDown;
        // A held before dialogue reaches its hold handler without confirming.
        if ((menu & GAME_OPTIONS_INPUT_DIALOGUE) && !(sInputs[0].blocked & A_BUTTON)
            && ((accepted & A_BUTTON) || sInputs[0].held[15] != 0)) {
            carryHeld |= A_BUTTON;
        }
        if (!sMenu && (menu & GAME_OPTIONS_INPUT_PAUSE) && game_options_get(GO_PAUSED_CAMERA)) {
            // A C button pressed alongside Start is not a hold from gameplay.
            carryHeld |= accepted & ~gControllers[0].buttonPressed
                         & (U_CBUTTONS | D_CBUTTONS | L_CBUTTONS | R_CBUTTONS);
        }
    }
    if (!changed && sConnected && !(bits & (1 << sPrimary)) && !menu && !demo && file >= 0
        && game_options_get(GO_PAUSE_DISCONNECT)) {
        sDisconnect = 1;
    }
    if (contextChanged) {
        memset(sKeyboard, 0, sizeof(sKeyboard));
    }
    if (changed) {
        for (s32 i = 0; i < MAX_NUM_PLAYERS; i++) {
            sInputs[i].port = -2;
            sInputs[i].carryHeld = 0;
        }
        sInputs[0].carryHeld = carryHeld;
        sDisconnect = 0;
    }
    sSettings = settings;
    sFile = file;
    sMenu = menu;
    sDemo = demo;
    sPrimary = primary;
    sConnected = connected;
    // Keep physical Start available during attract demos, with a virtual pad when none is attached.
    s32 port = primary;
    if (!connected) {
        port = menu ? first : -1;
    }
    if (demo && port < 0) {
        port = first >= 0 ? first : 0;
    }
    if (!demo && sKeyboardScan != KEYBOARD_SCAN_OFF) {
        if (sKeyboardScan == KEYBOARD_SCAN_BOOT && file >= 0) {
            // Direct-to-level builds bypass file select.
            game_options_keyboard_finish();
        } else if (port < 0) {
            observe_file_select_stick(-1, 0, 0);
        } else {
            observe_file_select_stick(port, gControllerPads[port].stick_x,
                                      gControllerPads[port].stick_y);
        }
    }
    link_controller(&gControllers[0], port);
    bits &= port >= 0 ? ~(1 << port) : 0xFF;
    for (s32 i = 1; i < MAX_NUM_PLAYERS; i++) {
        port = first_connected(bits);
        link_controller(&gControllers[i], port);
        if (port >= 0) {
            bits &= ~(1 << port);
        }
    }
}

static u16 physical_buttons(struct Controller *controller) {
    OSContPadEx *pad = controller->controllerData;
    u16 buttons = pad->button;
    if ((controller->statusData->type & CONT_CONSOLE_MASK) == CONT_CONSOLE_GCN) {
        buttons &= ~(Z_TRIG | L_TRIG);
        if (pad->button & Z_TRIG) {
            buttons |= L_TRIG;
        }
        if (pad->l_trig > 85) {
            buttons |= Z_TRIG;
        }
    }
    return sSettings.swapLR ? game_options_swap_buttons(buttons, L_TRIG, R_TRIG) : buttons;
}

static u16 filter_buttons(struct OptionsInputState *state, u16 raw, s32 menu) {
    u16 result = raw & START_BUTTON;
    s32 debounce = !menu && sSettings.debounceFrames ? sSettings.debounceFrames : 1;
    s32 minimumHold = !menu && sSettings.minimumHoldFrames ? sSettings.minimumHoldFrames : 1;
    for (s32 bit = 0; bit < 16; bit++) {
        u16 mask = 1 << bit;
        if (mask == START_BUTTON) {
            continue;
        }
        if (raw & mask) {
            state->released[bit] = 0;
            if (state->ready & mask) {
                if (state->held[bit] < minimumHold) {
                    state->held[bit]++;
                }
                if (state->held[bit] >= minimumHold) {
                    state->accepted |= mask;
                    state->ready &= ~mask;
                }
            }
            result |= state->accepted & mask;
        } else {
            state->held[bit] = 0;
            state->accepted &= ~mask;
            if (state->released[bit] < debounce) {
                state->released[bit]++;
            }
            if (state->released[bit] >= debounce) {
                state->ready |= mask;
            }
        }
    }
    return result;
}

static u16 resolve_keyboard_axis(u16 held, u16 newlyHeld, u16 previous, u16 axis) {
    held &= axis;
    if (held != axis) {
        return held;
    }
    newlyHeld &= axis;
    return newlyHeld == 0 || newlyHeld == axis ? previous & axis : newlyHeld;
}

static u16 resolve_keyboard_dpad(struct KeyboardInputState *state, u16 buttons, u16 previous) {
    u16 newlyHeld = buttons & ~state->directions;
    state->directions = buttons & (L_JPAD | R_JPAD | U_JPAD | D_JPAD);
    return (buttons & ~(L_JPAD | R_JPAD | U_JPAD | D_JPAD))
           | resolve_keyboard_axis(buttons, newlyHeld, previous, L_JPAD | R_JPAD)
           | resolve_keyboard_axis(buttons, newlyHeld, previous, U_JPAD | D_JPAD);
}

static s32 update_keyboard_speed(struct KeyboardInputState *state, u16 held, u16 pressed, s32 bypass) {
    static const u8 presetSpeed[] = { 80, 30, 20, 100 };
    if (bypass) {
        return 100;
    }
    s32 preset = game_options_get(GO_KEYBOARD_TOGGLE_SPEED);
    if (preset == KEYBOARD_SPEED_NONE) {
        state->toggled = FALSE;
    }
    u16 toggleButton =
        game_options_get(GO_KEYBOARD_TOGGLE_BUTTON) == KEYBOARD_TOGGLE_LEFT ? L_JPAD : R_JPAD;
    s32 clutch = game_options_get(GO_KEYBOARD_CLUTCH);
    if (clutch) {
        state->toggled = FALSE;
        if (preset != KEYBOARD_SPEED_NONE && (held & toggleButton)) {
            return presetSpeed[preset];
        }
    }
    s32 toggle = !clutch && preset != KEYBOARD_SPEED_NONE && (pressed & toggleButton);
    s32 step = 0;
    if (game_options_get(GO_KEYBOARD_DPAD_SPEED)) {
        if (pressed & U_JPAD) {
            step = KEYBOARD_SPEED_STEP;
        } else if (pressed & D_JPAD) {
            step = -KEYBOARD_SPEED_STEP;
        }
    }

    s32 speed = state->toggled ? presetSpeed[preset] : state->speed;
    if (toggle && step == 0) {
        state->toggled = !state->toggled;
    } else if (!toggle && step != 0) {
        speed += step;
        state->speed = MIN(MAX(speed, KEYBOARD_SPEED_STEP), 100);
        state->toggled = FALSE;
    }
    return state->toggled ? presetSpeed[preset] : state->speed;
}

static void snap_keyboard_stick(struct Controller *controller, s32 speed) {
    s32 x = controller->rawStickX;
    s32 y = controller->rawStickY;
    s32 absX = x < 0 ? -x : x;
    s32 absY = y < 0 ? -y : y;
    if (absX <= KEYBOARD_STICK_DEADZONE && absY <= KEYBOARD_STICK_DEADZONE) {
        controller->rawStickX = controller->rawStickY = 0;
        controller->stickX = controller->stickY = controller->stickMag = 0.0f;
        return;
    }

    // tan(22.5 degrees) gives the boundary between a cardinal and a diagonal.
    s32 directionX = absX < absY * 0.41421356f ? 0 : (x < 0 ? -1 : 1);
    s32 directionY = absY < absX * 0.41421356f ? 0 : (y < 0 ? -1 : 1);
    s32 diagonal = directionX != 0 && directionY != 0;
    f32 axis = (diagonal ? 45.254834f : 64.0f) * speed / 100.0f;
    s32 rawAxis = diagonal ? 90 : 127;
    controller->stickX = directionX * axis;
    controller->stickY = directionY * axis;
    controller->stickMag = 64.0f * speed / 100.0f;
    controller->rawStickX = directionX * rawAxis;
    controller->rawStickY = directionY * rawAxis;
}

static void apply_movement_gate_notches(struct Controller *controller) {
    // Tangents for 0 to 15 degrees allow angle comparisons without trigonometry.
    static const f32 notchSlopes[] = {
        0.00000000f, 0.01745506f, 0.03492077f, 0.05240778f, 0.06992681f, 0.08748866f,
        0.10510424f, 0.12278456f, 0.14054083f, 0.15838444f, 0.17632698f, 0.19438031f,
        0.21255656f, 0.23086819f, 0.24932800f, 0.26794919f,
    };
    u8 degrees = game_options_get(GO_MOVEMENT_GATE_NOTCHES);
    f32 magnitude = controller->stickMag;
    if (!degrees || magnitude < MOVEMENT_GATE_MIN_MAGNITUDE) {
        return;
    }

    f32 x = controller->stickX;
    f32 y = controller->stickY;
    f32 absX = x < 0.0f ? -x : x;
    f32 absY = y < 0.0f ? -y : y;
    f32 slope = notchSlopes[degrees];
    if (absY <= absX * slope) {
        controller->stickX = x < 0.0f ? -magnitude : magnitude;
        controller->stickY = 0.0f;
    } else if (absX <= absY * slope) {
        controller->stickX = 0.0f;
        controller->stickY = y < 0.0f ? -magnitude : magnitude;
    } else {
        // On axes rotated 45 degrees, the diagonal's angular error is the difference over the sum.
        f32 difference = absX >= absY ? absX - absY : absY - absX;
        if (difference <= (absX + absY) * slope) {
            f32 diagonal = magnitude * 0.70710678f;
            controller->stickX = x < 0.0f ? -diagonal : diagonal;
            controller->stickY = y < 0.0f ? -diagonal : diagonal;
        }
    }
}

#ifdef REONUCAM
static u16 camera_stick_c_buttons(f32 x, f32 y) {
    f32 absX = x < 0.0f ? -x : x;
    f32 absY = y < 0.0f ? -y : y;
    u16 buttons = 0;
    // The second button requires a stick direction within ten degrees of a diagonal.
    if (absX > CAMERA_STICK_C_THRESHOLD && absX >= absY * CAMERA_STICK_DIAGONAL_RATIO) {
        buttons |= x < 0.0f ? L_CBUTTONS : R_CBUTTONS;
    }
    if (absY > CAMERA_STICK_C_THRESHOLD && absY >= absX * CAMERA_STICK_DIAGONAL_RATIO) {
        buttons |= y < 0.0f ? D_CBUTTONS : U_CBUTTONS;
    }
    return buttons;
}
#endif

static void read_controller(struct Controller *controller, struct OptionsInputState *state, s32 menu,
                            struct KeyboardInputState *keyboard, s32 demo) {
    OSContPadEx *pad = controller->controllerData;
    u16 buttons = 0;
    u16 blockedCameraButtons = 0;
#ifdef REONUCAM
    s32 cameraTransition = (menu & (GAME_OPTIONS_INPUT_PAUSE | GAME_OPTIONS_INPUT_WARP)) != 0;
    s32 cameraButtons = !demo && controller == &gControllers[0]
                        && (cameraTransition || !(menu & ~GAME_OPTIONS_INPUT_DEBUG_FLY));
#endif
    if (controller == &gControllers[0]) {
        sCameraStickMapsCButtons = FALSE;
        sKeyboardSpeedButtons = 0;
    }
    if (pad != NULL && (pad->errno == 0 || demo)) {
        buttons = demo ? pad->button : physical_buttons(controller);
#ifdef REONUCAM
        if (cameraButtons) {
            s32 mode = game_options_get(GO_CAMERA_STICK);
            s32 port = camera_stick_port(controller->port, mode);
            s32 nativeStick =
                port >= 0 && port == controller->port && mode != GAME_OPTIONS_CAMERA_STICK_PORT_2;
            // Port 2 shares digital C bits with the primary pad during pauses and warps.
            // In gameplay, use calibrated emulation for native C-stick chords.
            s32 filterCButtons = game_options_get(GO_IGNORE_C_STICK_BUTTONS)
                                 || (cameraTransition ? mode != GAME_OPTIONS_CAMERA_STICK_PORT_2
                                                      : nativeStick && (buttons & R_TRIG));
            if (port >= 0 && filterCButtons) {
                const u16 cButtons = U_CBUTTONS | D_CBUTTONS | L_CBUTTONS | R_CBUTTONS;
                if (cameraTransition) {
                    blockedCameraButtons = buttons & cButtons;
                }
                buttons &= ~cButtons;
                sCameraStickMapsCButtons = TRUE;
            }
            if (nativeStick && !cameraTransition) {
                sCameraStickMapsCButtons = TRUE;
                if (buttons & GCN_X_BUTTON) {
                    buttons |= U_CBUTTONS;
                }
                if (buttons & GCN_Y_BUTTON) {
                    buttons |= D_CBUTTONS;
                }
            }
        }
#endif
        controller->rawStickX = pad->stick_x;
        controller->rawStickY = pad->stick_y;
    } else {
        controller->rawStickX = controller->rawStickY = 0;
    }
    if (state->port != controller->port) {
        u16 carryHeld = state->carryHeld & buttons;
        memset(state, 0, sizeof(*state));
        state->port = controller->port;
        state->blocked = demo ? 0 : buttons & ~carryHeld;
        if (controller == &gControllers[0] && sStartClaim) {
            state->blocked &= ~START_BUTTON;
        }
        state->ready = 0xFFFF;
        controller->buttonDown = carryHeld;
    }
    // If the analogue source disconnects during a pause or warp, a suppressed C hold
    // still has to be released before digital camera input can resume.
    state->blocked = (state->blocked & buttons) | blockedCameraButtons;
    buttons &= ~state->blocked;
#ifdef REONUCAM
    if (controller == &gControllers[0]) {
        f32 x, y;
        if (cameraButtons && !cameraTransition && (buttons & R_TRIG)
            && !(buttons & (U_CBUTTONS | D_CBUTTONS | L_CBUTTONS | R_CBUTTONS))
            && game_options_get(GO_CAMERA_STICK_R_SHORTCUTS)
            && game_options_input_camera_stick(&x, &y)) {
            u16 stickButtons = camera_stick_c_buttons(x, y);
            sCameraStickMapsCButtons = TRUE;
            sCameraStickConsumesR |= stickButtons != 0;
            buttons |= stickButtons;
        } else {
            sCameraStickConsumesR = FALSE;
        }
    }
#endif
    buttons = demo ? buttons : filter_buttons(state, buttons, menu & ~GAME_OPTIONS_INPUT_DEBUG_FLY);
    if (!demo && game_options_get(GO_KEYBOARD_MODE)) {
        if (!keyboard->speed || keyboard->port != controller->port) {
            *keyboard = (struct KeyboardInputState){ .port = controller->port, .speed = 100 };
        }
        u16 previousDirections = keyboard->directions;
        buttons = resolve_keyboard_dpad(keyboard, buttons, controller->buttonDown);
        u16 pressed = buttons & ~controller->buttonDown & ~previousDirections;
        s32 speed = update_keyboard_speed(keyboard, buttons, pressed, menu);
        snap_keyboard_stick(controller, speed);
        if (!menu && controller == &gControllers[0]) {
            // Reserve speed commands for movement while keeping the sampled buttons.
            if (game_options_get(GO_KEYBOARD_DPAD_SPEED)) {
                sKeyboardSpeedButtons = U_JPAD | D_JPAD;
            }
            if (game_options_get(GO_KEYBOARD_TOGGLE_SPEED) != KEYBOARD_SPEED_NONE) {
                s32 toggleLeft = game_options_get(GO_KEYBOARD_TOGGLE_BUTTON) == KEYBOARD_TOGGLE_LEFT;
                sKeyboardSpeedButtons |= toggleLeft ? L_JPAD : R_JPAD;
            }
        }
    } else {
        keyboard->speed = 0;
        if (demo) {
            adjust_analog_stick(controller);
        } else {
            adjust_analog_stick_range(controller, game_options_get(GO_DEADZONE),
                                      game_options_get(GO_MOVEMENT_FULL_INPUT));
            if (!menu && controller == &gControllers[0]) {
                apply_movement_gate_notches(controller);
            }
        }
    }
    controller->buttonPressed = buttons & ~controller->buttonDown;
    controller->buttonReleased = controller->buttonDown & ~buttons;
    controller->buttonDown = buttons;
}

void game_options_input_read(s32 menu, s32 demo) {
    for (s32 i = 0; i < MAX_NUM_PLAYERS; i++) {
        read_controller(&gControllers[i], &sInputs[i], menu, &sKeyboard[i], demo && i == 0);
    }
    if (game_options_input_take_disconnect()) {
        // Use the ordinary pause gate so dialogue, warps and special-room locks
        // reject this request in exactly the same way as a physical Start press.
        gControllers[0].buttonPressed |= START_BUTTON;
    }
}

s32 game_options_input_take_disconnect(void) {
    s32 pending = sDisconnect && game_options_get(GO_PAUSE_DISCONNECT);
    sDisconnect = 0;
    return pending;
}
