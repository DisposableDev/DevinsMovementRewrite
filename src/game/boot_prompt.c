#include <ultra64.h>
#include "sm64.h"
#include "boot_prompt.h"
#include "area.h"
#include "emutest.h"
#include "game_init.h"
#include "gfx_dimensions.h"
#include "ingame_menu.h"
#include "jrb_simpleflips.h"
#include "main.h"
#include "memory.h"
#include "player_stats_menu.h"
#include "segment2.h"

static void begin_startup_prompt(s32 choiceX, s32 halfWidth, s32 ready, u8 alpha) {
    create_dl_ortho_matrix();
    gSPDisplayList(gDisplayListHead++, dl_shade_screen_begin);
    gDPSetPrimColor(gDisplayListHead++, 0, 0, 0, 0, 0, 255);
    gDPFillRectangle(gDisplayListHead++, GFX_DIMENSIONS_RECT_FROM_LEFT_EDGE(0), 0,
                     GFX_DIMENSIONS_RECT_FROM_RIGHT_EDGE(0), SCREEN_HEIGHT);
    if (ready) {
        gDPSetPrimColor(gDisplayListHead++, 0, 0, 255, 215, 70, 255);
        gDPFillRectangle(gDisplayListHead++, choiceX - halfWidth, SCREEN_HEIGHT - 94,
                         choiceX + halfWidth, SCREEN_HEIGHT - 92);
    }
    gSPDisplayList(gDisplayListHead++, dl_shade_screen_end);
    gSPDisplayList(gDisplayListHead++, dl_ia_text_begin);
    gDPSetEnvColor(gDisplayListHead++, 255, 255, 255, alpha);
}

static void end_startup_prompt(s32 choiceX, const char *choice, s32 ready) {
    if (ready) {
        gDPSetEnvColor(gDisplayListHead++, 255, 215, 70, 255);
    }
    player_stats_menu_text_centered(choiceX, 94, choice);
    gSPDisplayList(gDisplayListHead++, dl_ia_text_end);
}

void draw_startup_prompt(const char *first, const char *second, const char *third, s32 asking, s32 yes,
                         s32 ready, u8 alpha) {
    s32 choiceX = 160;
    s32 halfWidth = 21;
    const char *choice = "Continue";
    if (asking) {
        choiceX = yes ? 126 : 194;
        halfWidth = yes ? 9 : 7;
        choice = yes ? "Yes" : "No";
    }

    begin_startup_prompt(choiceX, halfWidth, ready, alpha);
    player_stats_menu_text_centered(160, third ? 152 : 144, first);
    player_stats_menu_text_centered(160, third ? 136 : 128, second);
    if (third) {
        player_stats_menu_text_centered(160, 120, third);
    }
    if (asking) {
        player_stats_menu_text_centered(yes ? 194 : 126, 94, yes ? "No" : "Yes");
    }
    end_startup_prompt(choiceX, choice, ready);
}

enum FramebufferPrompt {
    FB_CHECK,
    FB_ASK,
    FB_RESTART,
    FB_IGNORE,
    FB_DONE,
};

static void draw_framebuffer_prompt(enum FramebufferPrompt page, s32 restart, s32 ready, u8 alpha) {
    s32 luna = gProject64Edition == PROJECT64_LUNA;
    s32 unknown = gProject64Edition == PROJECT64_UNIDENTIFIED;
    s32 choiceX = 160;
    s32 halfWidth = page == FB_RESTART ? 12 : 21;
    if (page == FB_ASK) {
        choiceX = restart ? 126 : 194;
        halfWidth = restart ? 19 : 16;
    }
    const char *choice;

    begin_startup_prompt(choiceX, halfWidth, ready, alpha);
    if (page == FB_ASK) {
        const char *question = luna ? "Are you using Luna's Project64?" : "Are you using Project64?";
        if (unknown) {
            question = "Are you using Project64 or Luna's Project64?";
        }
        player_stats_menu_text_centered(160, 176, question);
        player_stats_menu_text_centered(160, 160, "Framebuffer emulation wasn't detected.");
        if (gSystemCapabilities & PROJECT64_VIDEO_FB_DISABLED) {
            player_stats_menu_text_centered(160, 144, "Enable it in Project64 Video,");
        } else {
            player_stats_menu_text_centered(160, 144, "Enable 'Emulate frame buffer' in GLideN64,");
        }
        player_stats_menu_text_centered(160, 128, "then restart the emulator.");
        player_stats_menu_text_centered(restart ? 194 : 126, 94, restart ? "Ignore" : "Restart");
        choice = restart ? "Restart" : "Ignore";
    } else if (page == FB_RESTART) {
        const char *close = luna ? "Close Luna's Project64 completely." : "Close Project64 completely.";
        player_stats_menu_text_centered(160, 160, unknown ? "Close the emulator completely." : close);
        player_stats_menu_text_centered(160, 144, "Then reopen it and load the ROM again.");
        choice = "Back";
    } else {
        player_stats_menu_text_centered(160, 160, "Graphics will most likely be broken.");
        player_stats_menu_text_centered(160, 144, "This screen will show up on the next hard boot.");
        choice = "Continue";
    }
    player_stats_menu_text_centered(160, 62, "Also, consider using a modern emulator,");
    player_stats_menu_text_centered(160, 46, "such as Parallel Launcher or Rosalie's Mupen GUI.");
    end_startup_prompt(choiceX, choice, ready);
}

#if !defined(SKIP_TITLE_SCREEN) && !defined(TEST_LEVEL)
static s32 sBootSplashFinished;

s32 lvl_finish_boot_splash(UNUSED s16 arg, UNUSED s32 unused) {
    sBootSplashFinished = TRUE;
    return 0;
}
#endif

// Let the logo play while watching for delayed writes. Never seed markers
// again over a visible frame or stall the renderer during the animation.
static s32 update_framebuffer_prompt(void) {
    static enum FramebufferPrompt page = FB_CHECK;
    static s32 restart = TRUE;
    static s32 frame;

    if (page == FB_CHECK) {
        const u32 warning =
            FRAMEBUFFER_CLEAR_UNOBSERVED | FRAMEBUFFER_EMULATION_DISABLED | PROJECT64_VIDEO_FB_DISABLED;
        if (gBootedFromSoftReset || !(gEmulator & EMU_PROJECT64) || !(gSystemCapabilities & warning)) {
            page = FB_DONE;
        } else {
#if !defined(SKIP_TITLE_SCREEN) && !defined(TEST_LEVEL)
            if (gSystemCapabilities & FRAMEBUFFER_CLEAR_UNOBSERVED) {
                if (sBootSplashFinished) {
                    wait_for_graphics_task();
                }
                if (sample_startup_framebuffer() != FRAMEBUFFER_CLEAR_UNOBSERVED) {
                    gSystemCapabilities &= ~FRAMEBUFFER_CLEAR_UNOBSERVED;
                    page = FB_DONE;
                    return FALSE;
                }
            }
            if (!sBootSplashFinished && !jrb_simpleflips_is_game_over()) {
                return FALSE;
            }
#endif
            page = FB_ASK;
            osViBlack(FALSE);
        }
    }
    if (page == FB_DONE) {
        return FALSE;
    }

    const s32 fade = gPal50 ? 13 : 15;
    const s32 delay = fade + (gPal50 ? 75 : 90);
    if (frame < delay) {
        frame++;
    }
    if (frame == delay) {
        u16 pressed = gPlayer1Controller->buttonPressed;
        s32 confirm = pressed & (A_BUTTON | START_BUTTON);
        if (page == FB_ASK) {
            s32 x = gPlayer1Controller->rawStickX;
            if (x < -30 || (pressed & L_JPAD)) {
                restart = TRUE;
            } else if (x > 30 || (pressed & R_JPAD)) {
                restart = FALSE;
            }
            if (confirm) {
                page = restart ? FB_RESTART : FB_IGNORE;
            }
        } else if (pressed & B_BUTTON) {
            page = FB_ASK;
        } else if (confirm) {
            page = page == FB_IGNORE ? FB_DONE : FB_ASK;
        }
    }

    init_rcp(CLEAR_ZBUFFER);
    if (page == FB_DONE) {
        clear_framebuffer(0);
    } else {
        gSPViewport(gDisplayListHead++, VIRTUAL_TO_PHYSICAL(&gViewport));
        draw_framebuffer_prompt(page, restart, frame == delay, frame < fade ? 255 * frame / fade : 255);
    }
    end_master_display_list();
    alloc_display_list(0);
    return TRUE;
}

#define PAL_BOOT_CHORD (C_BUTTONS | A_BUTTON | B_BUTTON | START_BUTTON)
#define PAL_BLACK_FRAMES 13
#define PAL_FADE_FRAMES 13
#define PAL_READ_FRAMES 75

// Inspect the raw first poll because held-button filtering hides the chord.
static s32 boot_chord_port(void) {
    if (gConfig.tvType == MODE_PAL) {
        for (s32 i = 0; i < MAXCONTROLLERS; i++) {
            if (!gControllerPads[i].errno
                && (gControllerPads[i].button & PAL_BOOT_CHORD) == PAL_BOOT_CHORD) {
                return i;
            }
        }
    }
    return -1;
}

s32 update_boot_video_prompt(void) {
    static s32 port = -2;
    static s32 yes = TRUE;
    static s32 released;
    static u16 previous;
    static s32 frame;

    if (port == -2) {
        port = boot_chord_port();
        if (port >= 0) {
            set_pal50_mode(TRUE);
            osViBlack(FALSE);
        }
    }
    if (port < 0) {
        return update_framebuffer_prompt();
    }
    if (gControllerPads[port].errno) {
        released = FALSE;
        if (gPlayer1Controller->port >= 0) {
            port = gPlayer1Controller->port;
        }
    }
    OSContPadEx *pad = &gControllerPads[port];
    u16 buttons = pad->errno ? 0 : pad->button;
    u16 pressed = buttons & ~previous;
    previous = buttons;
    if (!pad->errno && !(buttons & PAL_BOOT_CHORD)) {
        released = TRUE;
    }
    const s32 full = PAL_BLACK_FRAMES + PAL_FADE_FRAMES - 1;
    s32 ready = frame >= full + PAL_READ_FRAMES && released;
    if (ready) {
        if (pad->stick_x < -30 || (pressed & L_JPAD)) {
            yes = TRUE;
        } else if (pad->stick_x > 30 || (pressed & R_JPAD)) {
            yes = FALSE;
        }
        if (pressed & (A_BUTTON | START_BUTTON)) {
            set_pal50_mode(yes);
            port = -1;
        }
    }

    init_rcp(CLEAR_ZBUFFER);
    if (frame < PAL_BLACK_FRAMES || port < 0) {
        clear_framebuffer(0);
    } else {
        u8 alpha = frame >= full ? 255 : 255 * (frame - PAL_BLACK_FRAMES + 1) / PAL_FADE_FRAMES;
        gSPViewport(gDisplayListHead++, VIRTUAL_TO_PHYSICAL(&gViewport));
        draw_startup_prompt("Enable 50Hz mode? This is for PAL", "displays that don't support 60Hz.",
                            "Gameplay will be slower.", TRUE, yes, ready, alpha);
    }
    if (frame < full + PAL_READ_FRAMES) {
        frame++;
    }
    end_master_display_list();
    alloc_display_list(0);
    return TRUE;
}
