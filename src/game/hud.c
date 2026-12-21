#include <PR/ultratypes.h>

#include "sm64.h"
#include "actors/common1.h"
#include "buffers/buffers.h"
#include "gfx_dimensions.h"
#include "game_init.h"
#include "main.h"
#include "level_update.h"
#include "mario.h"
#include "mario_actions_automatic.h"
#include "camera.h"
#include "print.h"
#include "ingame_menu.h"
#include "hud.h"
#include "game_options_menu.h"
#include "game_options.h"
#include "game_timing_runtime.h"
#include "player_stats_menu.h"
#include "input_display.h"
#include "segment2.h"
#include "text_strings.h"
#include "area.h"
#include "save_file.h"
#include "print.h"
#include "engine/surface_load.h"
#include "engine/math_util.h"
#include "puppyprint.h"
#include "dialog_ids.h"
#include "object_list_processor.h"

#include "config.h"

/* @file hud.c
 * This file implements HUD rendering and power meter animations.
 * That includes stars, lives, coins, camera status, power meter, timer
 * cannon reticle, and the unused keys.
 **/

#ifdef BREATH_METER
#define HUD_BREATH_METER_X 40
#define HUD_BREATH_METER_Y 32
#define HUD_BREATH_METER_HIDDEN_Y -20
#endif

// ------------- FPS COUNTER ---------------
// To use it, call print_fps(x,y); every frame.
#ifdef USE_PROFILER
float profiler_get_fps();
#else
#define FRAMETIME_COUNT 30

static u32 frameVblankCounts[FRAMETIME_COUNT];
static u32 frameVblankTotal;
static u32 prevFpsVblanks;
static u8 curFrameTimeIndex;
static u8 fpsSampleCount;
static u8 fpsInitialized;
static f32 fpsViRate;

// Call once per frame
f32 calculate_and_update_fps() {
    u32 curVblanks = gNumVblanks;

    if (!fpsInitialized) {
        prevFpsVblanks = curVblanks;
        fpsViRate = get_vi_refresh_rate();
        fpsInitialized = TRUE;
        return 0.0f;
    }

    frameVblankTotal -= frameVblankCounts[curFrameTimeIndex];
    frameVblankCounts[curFrameTimeIndex] = curVblanks - prevFpsVblanks;
    frameVblankTotal += frameVblankCounts[curFrameTimeIndex];
    prevFpsVblanks = curVblanks;

    curFrameTimeIndex++;
    if (curFrameTimeIndex >= FRAMETIME_COUNT) {
        curFrameTimeIndex = 0;
    }
    if (fpsSampleCount < FRAMETIME_COUNT) {
        fpsSampleCount++;
    }

    return frameVblankTotal ? fpsViRate * fpsSampleCount / frameVblankTotal : 0.0f;
}
#endif

void print_fps(s32 x, s32 y) {
#ifdef USE_PROFILER
    f32 fps = profiler_get_fps();
#else
    f32 fps = calculate_and_update_fps();
#endif
    char text[14];

    sprintf(text, "FPS %2.2f", fps);
#ifdef PUPPYPRINT
    print_small_text(x, y, text, PRINT_TEXT_ALIGN_LEFT, PRINT_ALL, FONT_OUTLINE);
#else
    print_text(x, y, text);
#endif
}

/**
 * @brief Print a large texture to the screen.
 *
 * This function can render an image of any size to the screen, supporting scale adjustments if
 * desirable. Most of the primitive display list commands will still need to be set manually outside of
 * this function (e.g. combiner, envcolor, texture filter, etc.)
 *
 * Note that 1-cycle must be used with this function, as it will not render correctly with copy mode.
 *
 * Display List Example Setup:
 *   gDPPipeSync        (gDisplayListHead++);
 *   gDPSetTexturePersp (gDisplayListHead++, G_TP_NONE);
 *   gDPSetCombineMode  (gDisplayListHead++, G_CC_FADEA, G_CC_FADEA);
 *   gDPSetTextureFilter(gDisplayListHead++, G_TF_POINT);
 *   gDPSetCycleType    (gDisplayListHead++, G_CYC_1CYCLE);
 *   gDPSetRenderMode   (gDisplayListHead++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
 *   gDPSetEnvColor     (gDisplayListHead++, 255, 255, 255, alpha);
 *
 *   draw_sprite(&gDisplayListHead, ...);
 *
 *   gDPPipeSync        (gDisplayListHead++);
 *   gDPSetTexturePersp (gDisplayListHead++, G_TP_PERSP);
 *   gDPSetCombineMode  (gDisplayListHead++, G_CC_SHADE, G_CC_SHADE);
 *   gDPSetTextureFilter(gDisplayListHead++, G_TF_BILERP);
 *
 * Helper function initially provided by devwizard (this has since been modified).
 *
 * @param dl The address of the display list head to use. Most commonly, this will be
 * "&gDisplayListHead".
 * @param texture The address of the texture to be rendered to the screen.
 * @param dlImgFormat The display list image format to be used for the texture.
 *   This function does not currently support CI textures.
 *   Example: "G_IM_FMT_RGBA"
 * @param dlImgSize The bit depth to be used for the texture.
 *   Example: "G_IM_SIZ_32b" for RGBA32 textures
 * @param bilerp Boolean for whether bilinear filtering should be used instead of point filtering.
 *   The actual texture filter display list command will need to be applied outside of this function.
 * @param textureWidth The pixel width of the source texture file.
 * @param textureHeight The pixel height of the source texture file.
 * @param x The x position from the left side of the screen to the left side of the texture.
 * @param y The y position from the top of the screen to the top of the texture.
 * @param displayWidth How wide the image should render, in pixels. This should match textureWidth if no
 * change.
 * @param displayHeight How tall the image should render, in pixels. This should match textureHeight if
 * no change.
 */
void draw_sprite(Gfx **dl, const void *texture, s32 dlImgFormat, s32 dlImgSize, s32 bilerp,
                 u32 textureWidth, u32 textureHeight, f32 x, f32 y, f32 displayWidth,
                 f32 displayHeight) {
    Gfx *dlHead = *dl;
    s32 sizeLoad = dlImgSize;
    s32 sizeLine = dlImgSize;
    s32 shift = 0;

    if (displayWidth <= 0.0f || displayHeight <= 0.0f) {
        // Cannot display negative width/height
        return;
    }

    u32 shiftedDisplayWidth = (u32) roundf(displayWidth * 4.0f);
    u32 shiftedDisplayHeight = (u32) roundf(displayHeight * 4.0f);
    s32 shiftedX = roundf(x * 4.0f);
    s32 shiftedY = roundf(y * 4.0f);

    if (shiftedDisplayWidth == 0 || shiftedDisplayHeight == 0 || textureWidth == 0
        || textureHeight == 0) {
        // Div by 0
        return;
    }

    u32 cw = 16 * (0x2448 >> (4 * dlImgSize) & 0xF);
    u32 ch = 16 * (0x2244 >> (4 * dlImgSize) & 0xF);
    u32 dsdx = ((0x400 * 4 * textureWidth) + (shiftedDisplayWidth / 2)) / shiftedDisplayWidth;
    u32 dtdy = ((0x400 * 4 * textureHeight) + (shiftedDisplayHeight / 2)) / shiftedDisplayHeight;

    if (dlImgSize == G_IM_SIZ_4b) {
        sizeLoad = G_IM_SIZ_8b;
        shift = 1;
    }
    if (dlImgSize == G_IM_SIZ_32b) {
        sizeLine = G_IM_SIZ_16b;
    }
    if (bilerp) {
        cw -= 2 << shift;
        ch -= 2 << shift;
    }

    gDPSetTextureImage(dlHead++, dlImgFormat, sizeLoad, textureWidth >> shift, texture);

    for (u32 ty = 0; ty < textureHeight; ty += ch) {
        u32 ult = ty;
        u32 lrt = ty + ch;
        if (lrt > textureHeight) {
            lrt = textureHeight;
        }

        s32 yl = shiftedY + ult * shiftedDisplayHeight / textureHeight;
        s32 yh = shiftedY + lrt * shiftedDisplayHeight / textureHeight;
        if (yh < 0 || yl > 4096) {
            continue;
        }

        s32 t = ult << 5;
        if (yl < 0) {
            t -= (yl * dtdy) >> 7;
            yl = 0;
        }

        if (bilerp) {
            if (ult > 0) {
                ult -= (1 << shift);
            }
            if (lrt < textureHeight) {
                lrt += (1 << shift);
            }
            t -= 16;
        }

        for (u32 tx = 0; tx < textureWidth; tx += cw) {
            u32 uls = tx;
            u32 lrs = tx + cw;
            if (lrs > textureWidth) {
                lrs = textureWidth;
            }

            s32 xl = shiftedX + uls * shiftedDisplayWidth / textureWidth;
            s32 xh = shiftedX + lrs * shiftedDisplayWidth / textureWidth;
            if (xh < 0 || xl > 4096) {
                continue;
            }

            s32 s = uls << 5;
            if (xl < 0) {
                s -= (xl * dsdx) >> 7;
                xl = 0;
            }

            if (bilerp) {
                if (uls > 0) {
                    uls -= (1 << shift);
                }
                if (lrs < textureWidth) {
                    lrs += (1 << shift);
                }
                s -= 16;
            }

            u32 line = (((lrs - uls) << sizeLine) + 14) >> 4;

            gDPPipeSync(dlHead++);
            gDPSetTile(dlHead++, dlImgFormat, sizeLoad, line, 0, 0, 0, 0, 0, 0, 0, 0, 0);
            gDPLoadSync(dlHead++);
            gDPLoadTile(dlHead++, 0, (uls) << G_TEXTURE_IMAGE_FRAC >> shift,
                        (ult) << G_TEXTURE_IMAGE_FRAC, (lrs - 1) << G_TEXTURE_IMAGE_FRAC >> shift,
                        (lrt - 1) << G_TEXTURE_IMAGE_FRAC);
            gDPSetTile(dlHead++, dlImgFormat, dlImgSize, line, 0, 0, 0, G_TX_CLAMP, 0, 0, G_TX_CLAMP, 0,
                       0);
            gDPSetTileSize(dlHead++, 0, (uls) << G_TEXTURE_IMAGE_FRAC, (ult) << G_TEXTURE_IMAGE_FRAC,
                           (lrs - 1) << G_TEXTURE_IMAGE_FRAC, (lrt - 1) << G_TEXTURE_IMAGE_FRAC);
            gSPTextureRectangle(dlHead++, xl, yl, xh, yh, 0, s, t, dsdx, dtdy);
        }
    }

    *dl = dlHead;
}

struct PowerMeterHUD {
    s8 animation;
    s16 x;
    s16 y;
};

struct CameraHUD {
    s16 status;
};

// Stores health segmented value defined by numHealthWedges
// When the HUD is rendered this value is 8, full health.
static s16 sPowerMeterStoredHealth;

static struct PowerMeterHUD sPowerMeterHUD = {
    POWER_METER_HIDDEN,
    HUD_POWER_METER_X,
    HUD_POWER_METER_HIDDEN_Y,
};

// Power Meter timer that keeps counting when it's visible.
// Gets reset when the health is filled and stops counting
// when the power meter is hidden.
s32 sPowerMeterVisibleTimer = 0;

#ifdef BREATH_METER
static s16 sBreathMeterStoredValue;
static struct PowerMeterHUD sBreathMeterHUD = {
    BREATH_METER_HIDDEN,
    HUD_BREATH_METER_X,
    HUD_BREATH_METER_HIDDEN_Y,
};
s32 sBreathMeterVisibleTimer = 0;
#endif

static struct CameraHUD sCameraHUD = { CAM_STATUS_NONE };

#define HUD_CAP_PICKUP_REVEAL_UPDATES (5 * 30)
#define HUD_CAP_GREEN_END_FRAMES (10 * 30)
#define HUD_CAP_RED_START_FRAMES (5 * 30 - 1)

#define HUD_IDLE_UPDATES 60
#define HUD_REVEAL_UPDATES 90
#define HUD_FADE_UPDATES 6
#define HUD_FADE_STEP ((255 + HUD_FADE_UPDATES - 1) / HUD_FADE_UPDATES)
#define HUD_BOWSER_POWER_METER_ALPHA 64
#define HUD_BOWSER_POWER_METER_FADE_STEP                                                               \
    ((255 - HUD_BOWSER_POWER_METER_ALPHA + HUD_FADE_UPDATES - 1) / HUD_FADE_UPDATES)

static u8 sHudIdleUpdates;
static u8 sCounterRevealUpdates;
static u8 sCameraRevealUpdates;
static u8 sCounterAlpha;
// Draw offsets only. Keep the meter animation and fade state in their original coordinates.
static s16 sHudEdgeX;
static s16 sHudEdgeY;
static u8 sCameraAlpha;
static u8 sCapTimerAlpha;
static u8 sPowerMeterAlpha = 255;
static u8 sCapTimerRevealUpdates;
static u16 sCapTimerPeak;
static u16 sCapTimerPrevious;
static u8 sStarRevealUpdates;

s16 hud_counter_offset_x(void) {
    // Keep POWER, counters, race time and badges together. The history columns
    // already reach the left edge of POWER in the ordinary layout.
    s16 offset = game_options_get(GO_REMOVE_HUD_OVERSCAN) ? 16 : 0;
#ifdef INPUT_DISPLAY
    if (game_options_get(GO_INPUT_DISPLAY)) {
        return offset;
    }
#endif
    return offset - game_options_hud_inset();
}

static s16 hud_tally_offset_x(void) {
    // Reserve the last digit of "star × 99" before the per-glyph clamp.
    // Move both tallies together so three-digit coin counts still fit.
    const s32 lastDigit = GFX_DIMENSIONS_RECT_FROM_RIGHT_EDGE(HUD_STARS_X) + 16 + 14 + 12;
    return MIN(sHudEdgeX, TEXRECT_MAX_X - lastDigit);
}

static void hud_update_cap_timer(struct MarioState *m) {
    u16 remaining = m->capTimer;
    if (remaining == 0 || !(m->flags & MARIO_SPECIAL_CAPS)) {
        sCapTimerPrevious = 0;
        sCapTimerPeak = 0;
        sCapTimerRevealUpdates = 0;
        return;
    }
    // A pickup or extension starts a fresh full bar; rendering never ticks it.
    if (sCapTimerPeak == 0 || remaining > sCapTimerPrevious) {
        sCapTimerPeak = remaining;
    }
    sCapTimerPrevious = remaining;
}

static void hud_approach_alpha(u8 *alpha, s32 visible) {
    if (visible) {
        *alpha = MIN(255, *alpha + HUD_FADE_STEP);
    } else {
        *alpha = MAX(0, *alpha - HUD_FADE_STEP);
    }
}

void hud_reset_auto_visibility(void) {
    sStarRevealUpdates = 0;
    sCapTimerRevealUpdates = 0;
    sCapTimerPrevious = 0;
    sCapTimerPeak = 0;
    sHudIdleUpdates = 0;
    sCounterRevealUpdates = HUD_REVEAL_UPDATES;
    sCameraRevealUpdates = 0;
    sCounterAlpha = 255;
    sPowerMeterAlpha = 255;
    sCapTimerAlpha = 255;
    sCameraAlpha = 0;
    sCameraHUD.status = CAM_STATUS_NONE;
}

void hud_reveal_counters(void) {
    sCounterRevealUpdates = HUD_REVEAL_UPDATES;
}

void hud_reveal_for_spawned_star(void) {
    sStarRevealUpdates = HUD_REVEAL_UPDATES;
}

void hud_reveal_cap_timer(void) {
    sCapTimerRevealUpdates = HUD_CAP_PICKUP_REVEAL_UPDATES;
    // Restart from the pickup's final countdown, even when it keeps a longer existing timer.
    sCapTimerPeak = 0;
}

void hud_reveal_after_pause(void) {
    sCounterRevealUpdates = HUD_REVEAL_UPDATES;
    sCameraRevealUpdates = HUD_REVEAL_UPDATES;
    sCounterAlpha = 255;
    sCapTimerAlpha = 255;
    sCameraAlpha = 255;
}

void hud_update_auto_visibility(struct MarioState *m) {
    s32 idleAction = m->action == ACT_IDLE || m->action == ACT_HOLD_IDLE
                     || m->action == ACT_HOLD_HEAVY_IDLE || m->action == ACT_START_SLEEPING
                     || m->action == ACT_SLEEPING;
    hud_update_cap_timer(m);
    if (gTimeStopState & TIME_STOP_ACTIVE) {
        if (sStarRevealUpdates != 0) {
            // The star-spawn cutscene can freeze gameplay while the HUD fades in.
            hud_approach_alpha(&sCounterAlpha, TRUE);
            hud_approach_alpha(&sCameraAlpha, TRUE);
            hud_approach_alpha(&sCapTimerAlpha, TRUE);
        }
        return;
    }

    if (m->bowserPowerMeterFadeFrames > 0) {
        sPowerMeterAlpha =
            MAX(HUD_BOWSER_POWER_METER_ALPHA, sPowerMeterAlpha - HUD_BOWSER_POWER_METER_FADE_STEP);
    } else {
        sPowerMeterAlpha = MIN(255, sPowerMeterAlpha + HUD_BOWSER_POWER_METER_FADE_STEP);
    }

    if (idleAction && m->floor != NULL && get_dialog_id() == DIALOG_NONE
        && (gCurrentArea == NULL || gCurrentArea->camera->cutscene == CUTSCENE_NONE)
        && !(m->input & INPUT_NONZERO_ANALOG) && m->controller->buttonDown == 0
        && m->lateralSpeed < 0.5f) {
        if (sHudIdleUpdates < HUD_IDLE_UPDATES) {
            sHudIdleUpdates++;
        }
    } else {
        sHudIdleUpdates = 0;
    }

    if (sCounterRevealUpdates > 0) {
        sCounterRevealUpdates--;
    }
    if (sCameraRevealUpdates > 0) {
        sCameraRevealUpdates--;
    }
    if (sCapTimerRevealUpdates > 0) {
        sCapTimerRevealUpdates--;
    }
    if (sStarRevealUpdates > 0) {
        sStarRevealUpdates--;
    }
    s32 keepVisible = sStarRevealUpdates || sHudIdleUpdates >= HUD_IDLE_UPDATES;
    hud_approach_alpha(&sCounterAlpha, keepVisible || sCounterRevealUpdates);
    hud_approach_alpha(&sCameraAlpha, keepVisible || sCameraRevealUpdates);
    // Low remaining time keeps the timer visible even while counters are hidden.
    s32 urgentCap =
        (m->flags & MARIO_SPECIAL_CAPS) && m->capTimer > 0 && m->capTimer <= HUD_CAP_GREEN_END_FRAMES;
    hud_approach_alpha(&sCapTimerAlpha,
                       keepVisible || urgentCap || sCapTimerRevealUpdates || sCounterRevealUpdates);
}

/**
 * Renders a rgba16 16x16 glyph texture from a table list.
 */
void render_hud_tex_lut(s32 x, s32 y, Texture *texture, s32 translucent) {
    Gfx *tempGfxHead = gDisplayListHead;

    gDPPipeSync(tempGfxHead++);
    gDPSetTextureImage(tempGfxHead++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, texture);
    gSPDisplayList(tempGfxHead++, &dl_hud_img_load_tex_block);
    gSPTextureRectangle(tempGfxHead++, x << 2, y << 2, (x + 15) << 2, (y + 15) << 2, G_TX_RENDERTILE, 0,
                        0, (translucent ? 1 : 4) << 10, 1 << 10);

    gDisplayListHead = tempGfxHead;
}

/**
 * Renders a rgba16 8x8 glyph texture from a table list.
 */
void render_hud_small_tex_lut(s32 x, s32 y, Texture *texture, s32 translucent) {
    Gfx *tempGfxHead = gDisplayListHead;

    gDPSetTile(tempGfxHead++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0,
               G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR,
               G_TX_NOMASK, G_TX_NOLOD);
    gDPTileSync(tempGfxHead++);
    gDPSetTile(tempGfxHead++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 2, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 3,
               G_TX_NOLOD, G_TX_CLAMP, 3, G_TX_NOLOD);
    gDPSetTileSize(tempGfxHead++, G_TX_RENDERTILE, 0, 0, (8 - 1) << G_TEXTURE_IMAGE_FRAC,
                   (8 - 1) << G_TEXTURE_IMAGE_FRAC);
    gDPPipeSync(tempGfxHead++);
    gDPSetTextureImage(tempGfxHead++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, texture);
    gDPLoadSync(tempGfxHead++);
    gDPLoadBlock(tempGfxHead++, G_TX_LOADTILE, 0, 0, 8 * 8 - 1, CALC_DXT(8, G_IM_SIZ_16b_BYTES));
    gSPTextureRectangle(tempGfxHead++, x << 2, y << 2, (x + 7) << 2, (y + 7) << 2, G_TX_RENDERTILE, 0,
                        0, (translucent ? 1 : 4) << 10, 1 << 10);

    gDisplayListHead = tempGfxHead;
}

/**
 * Renders power meter health segment texture using a table list.
 */
void render_power_meter_health_segment(s16 numHealthWedges) {
    Texture *(*healthLUT)[] = segmented_to_virtual(&power_meter_health_segments_lut);
    Gfx *tempGfxHead = gDisplayListHead;

    gDPPipeSync(tempGfxHead++);
    gDPSetTextureImage(tempGfxHead++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 1,
                       (*healthLUT)[numHealthWedges - 1]);
    gDPLoadSync(tempGfxHead++);
    gDPLoadBlock(tempGfxHead++, G_TX_LOADTILE, 0, 0, 32 * 32 - 1, CALC_DXT(32, G_IM_SIZ_16b_BYTES));
    gSP1Triangle(tempGfxHead++, 0, 1, 2, 0);
    gSP1Triangle(tempGfxHead++, 0, 2, 3, 0);

    gDisplayListHead = tempGfxHead;
}

/**
 * Renders power meter display lists.
 * That includes the "POWER" base and the colored health segment textures.
 */
static s16 hud_meter_draw_y(s16 y) {
    // Keep the damage animation clear of the course heading without changing its state.
    if (gMenuMode == MENU_MODE_RENDER_PAUSE_SCREEN && y < HUD_POWER_METER_Y) {
        return HUD_POWER_METER_Y;
    }
    return y;
}

void render_dl_power_meter(s16 numHealthWedges) {
    Mtx *mtx = alloc_display_list(sizeof(Mtx));

    if (mtx == NULL) {
        return;
    }

    guTranslate(mtx, (f32) (sPowerMeterHUD.x + sHudEdgeX),
                (f32) (hud_meter_draw_y(sPowerMeterHUD.y) + sHudEdgeY), 0);
    gSPMatrix(gDisplayListHead++, VIRTUAL_TO_PHYSICAL(mtx++), G_MTX_MODELVIEW | G_MTX_MUL | G_MTX_PUSH);
    s32 translucent = sPowerMeterAlpha < 255;
    gDPPipeSync(gDisplayListHead++);
    if (translucent) {
        gDPSetEnvColor(gDisplayListHead++, 255, 255, 255, sPowerMeterAlpha);
        gDPSetCombineLERP(gDisplayListHead++, 0, 0, 0, TEXEL0, TEXEL0, 0, ENVIRONMENT, 0, 0, 0, 0,
                          TEXEL0, TEXEL0, 0, ENVIRONMENT, 0);
        gDPSetRenderMode(gDisplayListHead++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
    } else {
        gDPSetCombineMode(gDisplayListHead++, G_CC_DECALRGBA, G_CC_DECALRGBA);
        gDPSetRenderMode(gDisplayListHead++, G_RM_TEX_EDGE, G_RM_TEX_EDGE2);
    }
    gSPDisplayList(gDisplayListHead++, &dl_power_meter_base);

    if (numHealthWedges != 0) {
        gSPDisplayList(gDisplayListHead++, &dl_power_meter_health_segments_begin);
        render_power_meter_health_segment(numHealthWedges);
    }
    gSPDisplayList(gDisplayListHead++, &dl_power_meter_health_segments_end);
    if (translucent) {
        gDPSetEnvColor(gDisplayListHead++, 255, 255, 255, 255);
    }

    gSPPopMatrix(gDisplayListHead++, G_MTX_MODELVIEW);
}

/**
 * Power meter animation called when there's less than 8 health segments
 * Checks its timer to later change into deemphasizing mode.
 */
void animate_power_meter_emphasized(void) {
    s16 hudDisplayFlags = gHudDisplay.flags;

    if (!(hudDisplayFlags & HUD_DISPLAY_FLAG_EMPHASIZE_POWER)) {
        if (sPowerMeterVisibleTimer == 45.0f) {
            sPowerMeterHUD.animation = POWER_METER_DEEMPHASIZING;
        }
    } else {
        sPowerMeterVisibleTimer = 0;
    }
}

/**
 * Power meter animation called after emphasized mode.
 * Moves power meter y pos speed until it's at 200 to be visible.
 */
static void animate_power_meter_deemphasizing(void) {
    s16 speed = 5;

    if (sPowerMeterHUD.y > HUD_POWER_METER_Y - 20) {
        speed = 3;
    }
    if (sPowerMeterHUD.y > HUD_POWER_METER_Y - 10) {
        speed = 2;
    }
    if (sPowerMeterHUD.y > HUD_POWER_METER_Y - 5) {
        speed = 1;
    }

    sPowerMeterHUD.y += speed;

    if (sPowerMeterHUD.y > HUD_POWER_METER_Y) {
        sPowerMeterHUD.y = HUD_POWER_METER_Y;
        sPowerMeterHUD.animation = POWER_METER_VISIBLE;
    }
}

/**
 * Power meter animation called when there's 8 health segments.
 * Moves power meter y pos quickly until it's at 301 to be hidden.
 */
static void animate_power_meter_hiding(void) {
    sPowerMeterHUD.y += 20;
    if (sPowerMeterHUD.y > HUD_POWER_METER_HIDDEN_Y) {
        sPowerMeterHUD.animation = POWER_METER_HIDDEN;
        sPowerMeterVisibleTimer = 0;
    }
}

/**
 * Handles power meter actions depending of the health segments values.
 */
void handle_power_meter_actions(s16 numHealthWedges) {
    // Show power meter if health is not full, less than 8
    if (numHealthWedges < 8 && sPowerMeterStoredHealth == 8
        && sPowerMeterHUD.animation == POWER_METER_HIDDEN) {
        sPowerMeterHUD.animation = POWER_METER_EMPHASIZED;
        sPowerMeterHUD.y = HUD_POWER_METER_EMPHASIZED_Y;
    }

    // Show power meter if health is full, has 8
    if (numHealthWedges == 8 && sPowerMeterStoredHealth == 7) {
        sPowerMeterVisibleTimer = 0;
    }

    // After health is full, hide power meter
    if (numHealthWedges == 8 && sPowerMeterVisibleTimer > 45.0f) {
        sPowerMeterHUD.animation = POWER_METER_HIDING;
    }

    // Update to match health value
    sPowerMeterStoredHealth = numHealthWedges;

#ifndef BREATH_METER
    // If Mario is swimming, keep power meter visible
    if ((gPlayerCameraState->action & ACT_FLAG_SWIMMING)
        || (mario_has_land_movement_underwater(gMarioState)
            && gMarioState->pos[1] < gMarioState->waterLevel - 100)) {
        if (sPowerMeterHUD.animation == POWER_METER_HIDDEN
            || sPowerMeterHUD.animation == POWER_METER_EMPHASIZED) {
            sPowerMeterHUD.animation = POWER_METER_DEEMPHASIZING;
            sPowerMeterHUD.y = HUD_POWER_METER_EMPHASIZED_Y;
        }
        sPowerMeterVisibleTimer = 0;
    }
#endif
}

/**
 * Renders the power meter that shows when Mario is in underwater
 * or has taken damage and has less than 8 health segments.
 * And calls a power meter animation function depending of the value defined.
 */
void render_hud_power_meter(void) {
    s16 shownHealthWedges = gHudDisplay.wedges;
    if (sPowerMeterHUD.animation != POWER_METER_HIDING) {
        handle_power_meter_actions(shownHealthWedges);
    }
    s32 visibility = game_options_get(GO_HUD);
    if (sPowerMeterHUD.animation == POWER_METER_HIDDEN) {
        if (visibility == 0) {
            s16 savedY = sPowerMeterHUD.y;
            sPowerMeterHUD.y = HUD_POWER_METER_Y;
            render_dl_power_meter(shownHealthWedges);
            sPowerMeterHUD.y = savedY;
        }
        return;
    }
    switch (sPowerMeterHUD.animation) {
        case POWER_METER_EMPHASIZED:
            animate_power_meter_emphasized();
            break;
        case POWER_METER_DEEMPHASIZING:
            animate_power_meter_deemphasizing();
            break;
        case POWER_METER_HIDING:
            animate_power_meter_hiding();
            break;
        default:
            break;
    }
    if (visibility != 2) {
        s16 savedY = sPowerMeterHUD.y;
        if (visibility == 0) {
            sPowerMeterHUD.y = HUD_POWER_METER_Y;
        }
        render_dl_power_meter(shownHealthWedges);
        sPowerMeterHUD.y = savedY;
    }
    sPowerMeterVisibleTimer++;
}

#ifdef BREATH_METER
/**
 * Renders breath meter health segment texture using a table list.
 */
void render_breath_meter_segment(s16 numBreathWedges) {
    Texture *(*breathLUT)[];
    breathLUT = segmented_to_virtual(&breath_meter_segments_lut);
    Gfx *tempGfxHead = gDisplayListHead;

    gDPPipeSync(tempGfxHead++);
    gDPSetTextureImage(tempGfxHead++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 1,
                       (*breathLUT)[numBreathWedges - 1]);
    gDPLoadSync(tempGfxHead++);
    gDPLoadBlock(tempGfxHead++, G_TX_LOADTILE, 0, 0, 32 * 32 - 1, CALC_DXT(32, G_IM_SIZ_16b_BYTES));
    gSP1Triangle(tempGfxHead++, 0, 1, 2, 0);
    gSP1Triangle(tempGfxHead++, 0, 2, 3, 0);

    gDisplayListHead = tempGfxHead;
}

/**
 * Renders breath meter display lists.
 * That includes the base and the colored segment textures.
 */
void render_dl_breath_meter(s16 numBreathWedges) {
    Mtx *mtx = alloc_display_list(sizeof(Mtx));

    if (mtx == NULL) {
        return;
    }

    guTranslate(mtx, (f32) (sBreathMeterHUD.x + game_options_hud_inset()), (f32) sBreathMeterHUD.y, 0);
    gSPMatrix(gDisplayListHead++, VIRTUAL_TO_PHYSICAL(mtx++), G_MTX_MODELVIEW | G_MTX_MUL | G_MTX_PUSH);
    gSPDisplayList(gDisplayListHead++, &dl_breath_meter_base);
    if (numBreathWedges != 0) {
        gSPDisplayList(gDisplayListHead++, &dl_breath_meter_health_segments_begin);
        render_breath_meter_segment(numBreathWedges);
        gSPDisplayList(gDisplayListHead++, &dl_breath_meter_health_segments_end);
    }
    gSPPopMatrix(gDisplayListHead++, G_MTX_MODELVIEW);
}

/**
 * Breath meter animation called after emphasized mode.
 * Moves breath meter y pos speed until it's visible.
 */
static void animate_breath_meter_sliding_in(void) {
    approach_s16_symmetric_bool(&sBreathMeterHUD.y, HUD_BREATH_METER_Y, 5);
    if (sBreathMeterHUD.y == HUD_BREATH_METER_Y) {
        sBreathMeterHUD.animation = BREATH_METER_VISIBLE;
    }
}

/**
 * Breath meter animation called when there's 8 health segments.
 * Moves breath meter y pos quickly until it's hidden.
 */
static void animate_breath_meter_sliding_out(void) {
    approach_s16_symmetric_bool(&sBreathMeterHUD.y, HUD_BREATH_METER_HIDDEN_Y, 20);
    if (sBreathMeterHUD.y == HUD_BREATH_METER_HIDDEN_Y) {
        sBreathMeterHUD.animation = BREATH_METER_HIDDEN;
    }
}

/**
 * Handles breath meter actions depending of the health segments values.
 */
void handle_breath_meter_actions(s16 numBreathWedges) {
    // Show breath meter if health is not full, less than 8
    if ((numBreathWedges < 8) && (sBreathMeterStoredValue == 8)
        && sBreathMeterHUD.animation == BREATH_METER_HIDDEN) {
        sBreathMeterHUD.animation = BREATH_METER_SHOWING;
        // sBreathMeterHUD.y         = HUD_BREATH_METER_Y;
    }
    // Show breath meter if breath is full, has 8
    if ((numBreathWedges == 8) && (sBreathMeterStoredValue == 7)) {
        sBreathMeterVisibleTimer = 0;
    }
    // After breath is full, hide breath meter
    if ((numBreathWedges == 8) && (sBreathMeterVisibleTimer > 45)) {
        sBreathMeterHUD.animation = BREATH_METER_HIDING;
    }
    // Update to match breath value
    sBreathMeterStoredValue = numBreathWedges;
    // If Mario is swimming, keep breath meter visible
    if ((gPlayerCameraState->action & ACT_FLAG_SWIMMING)
        || (mario_has_land_movement_underwater(gMarioState)
            && gMarioState->pos[1] < gMarioState->waterLevel - 100)) {
        if (sBreathMeterHUD.animation == BREATH_METER_HIDDEN) {
            sBreathMeterHUD.animation = BREATH_METER_SHOWING;
        }
        sBreathMeterVisibleTimer = 0;
    }
}

void render_hud_breath_meter(void) {
    s16 shownBreathAmount = gHudDisplay.breath;
    if (sBreathMeterHUD.animation != BREATH_METER_HIDING) {
        handle_breath_meter_actions(shownBreathAmount);
    }
    s32 visibility = game_options_get(GO_HUD);
    if (sBreathMeterHUD.animation == BREATH_METER_HIDDEN) {
        if (visibility == 0) {
            s16 savedY = sBreathMeterHUD.y;
            sBreathMeterHUD.y = HUD_BREATH_METER_Y;
            render_dl_breath_meter(shownBreathAmount);
            sBreathMeterHUD.y = savedY;
        }
        return;
    }
    switch (sBreathMeterHUD.animation) {
        case BREATH_METER_SHOWING:
            animate_breath_meter_sliding_in();
            break;
        case BREATH_METER_HIDING:
            animate_breath_meter_sliding_out();
            break;
        default:
            break;
    }
    if (visibility != 2) {
        s16 savedY = sBreathMeterHUD.y;
        if (visibility == 0) {
            sBreathMeterHUD.y = HUD_BREATH_METER_Y;
        }
        render_dl_breath_meter(shownBreathAmount);
        sBreathMeterHUD.y = savedY;
    }
    sBreathMeterVisibleTimer++;
}
#endif

/**
 * Renders the amount of lives Mario has.
 */
void render_hud_mario_lives(void) {
    s32 inset = game_options_hud_inset();
    print_text(GFX_DIMENSIONS_RECT_FROM_LEFT_EDGE(22) + inset, HUD_TOP_Y + sHudEdgeY,
               ","); // 'Mario Head' glyph
    print_text(GFX_DIMENSIONS_RECT_FROM_LEFT_EDGE(38) + inset, HUD_TOP_Y + sHudEdgeY, "*"); // 'X' glyph
    print_text_fmt_int(GFX_DIMENSIONS_RECT_FROM_LEFT_EDGE(54) + inset, HUD_TOP_Y + sHudEdgeY, "%d",
                       gHudDisplay.lives);
}

#ifdef VANILLA_STYLE_CUSTOM_DEBUG
void render_debug_mode(void) {
    print_text(180, 40, "DEBUG MODE");
    print_text_fmt_int(5, 20, "Z %d", gMarioState->pos[2]);
    print_text_fmt_int(5, 40, "Y %d", gMarioState->pos[1]);
    print_text_fmt_int(5, 60, "X %d", gMarioState->pos[0]);
    print_text_fmt_int(10, 100, "SPD %d", (s32) gMarioState->forwardVel);
    print_text_fmt_int(10, 120, "ANG 0*%04x", (u16) gMarioState->faceAngle[1]);
    print_fps(10, 80);
}
#endif

struct HudDecimalCache {
    s16 value;
    char text[7];
};

static void hud_print_decimal(s32 x, s32 y, s16 value, struct HudDecimalCache *cache) {
    if (cache->text[0] == 0 || cache->value != value) {
        s32 len = 0;
        format_integer(value, 10, cache->text, &len, 0, FALSE);
        cache->text[len] = 0;
        cache->value = value;
    }
    print_text(x, y, cache->text);
}

/**
 * Renders the amount of coins collected.
 */
static void render_hud_coins(s16 x, s16 y) {
    print_text(x, y, "$");      // 'Coin' glyph
    print_text(x + 16, y, "*"); // 'X' glyph
    static struct HudDecimalCache coins;
    hud_print_decimal(x + 30, y, gHudDisplay.coins, &coins);
}

/**
 * Renders the amount of stars collected.
 * Disables "X" glyph when Mario has 100 stars or more.
 */
void render_hud_stars(u8 alpha) {
    // Statistics owns the star counter's header space.
    if (pause_statistics_is_open()) {
        return;
    }
    u8 blinkAlpha = alpha;
    if (gHudFlash == HUD_FLASH_STARS && (game_options_get(GO_FLASHING) || (gGlobalTimer & 0x8))) {
        // Half opacity keeps the Reduced warning legible in the HUD glyph renderer.
        blinkAlpha = MIN(alpha, game_options_get(GO_FLASHING) ? 128 : OBJECT_BLINK_MIN_ALPHA);
    }
    print_text_set_alpha(blinkAlpha);
    s8 showX = (gHudDisplay.stars < 100);
    s32 x = GFX_DIMENSIONS_RECT_FROM_RIGHT_EDGE(HUD_STARS_X) + hud_tally_offset_x();
    print_text(x, HUD_TOP_Y + sHudEdgeY, "^"); // 'Star' glyph
    if (showX) {
        print_text(x + 16, HUD_TOP_Y + sHudEdgeY, "*"); // 'X' glyph
    }
    static struct HudDecimalCache stars;
    hud_print_decimal(x + 16 + (showX * 14), HUD_TOP_Y + sHudEdgeY, gHudDisplay.stars, &stars);
    print_text_set_alpha(alpha);
}

/**
 * Unused function that renders the amount of keys collected.
 * Leftover function from the beta version of the game.
 */
void render_hud_keys(void) {
    s16 i;

    for (i = 0; i < gHudDisplay.keys; i++) {
        print_text((i * 16) + 220, 142, "|"); // unused glyph - beta key
    }
}

/**
 * Renders the timer when Mario start sliding in PSS.
 */
void render_hud_timer(void) {
    // Keep the complete TIME row beside POWER at the widescreen inset.
    s32 lift = sHudEdgeY + (gMenuMode == MENU_MODE_RENDER_PAUSE_SCREEN ? HUD_PAUSE_RACE_SHIFT : 0);
    s32 offset = sHudEdgeX + (sHudEdgeX < 0 ? 4 : 0);
    Texture **hudLUT = segmented_to_virtual(main_hud_lut);
    u16 timerValFrames = gHudDisplay.timer;
    u16 timerMins = timerValFrames / (30 * 60);
    u16 timerSecs = (timerValFrames - (timerMins * 1800)) / 30;
    u16 timerFracSecs = ((timerValFrames - (timerMins * 1800) - (timerSecs * 30)) & 0xFFFF) / 3;

#if MULTILANG
    switch (eu_get_language()) {
        case LANGUAGE_ENGLISH:
            print_text(GFX_DIMENSIONS_RECT_FROM_RIGHT_EDGE(150) + offset, 185 + lift, "TIME");
            break;
        case LANGUAGE_FRENCH:
            print_text(GFX_DIMENSIONS_RECT_FROM_RIGHT_EDGE(155) + offset, 185 + lift, "TEMPS");
            break;
        case LANGUAGE_GERMAN:
            print_text(GFX_DIMENSIONS_RECT_FROM_RIGHT_EDGE(150) + offset, 185 + lift, "ZEIT");
            break;
    }
#else
    print_text(GFX_DIMENSIONS_RECT_FROM_RIGHT_EDGE(150) + offset, 185 + lift, "TIME");
#endif

    print_text_fmt_int(GFX_DIMENSIONS_RECT_FROM_RIGHT_EDGE(91) + offset, 185 + lift, "%0d", timerMins);
    print_text_fmt_int(GFX_DIMENSIONS_RECT_FROM_RIGHT_EDGE(71) + offset, 185 + lift, "%02d", timerSecs);
    print_text_fmt_int(GFX_DIMENSIONS_RECT_FROM_RIGHT_EDGE(37) + offset, 185 + lift, "%d",
                       timerFracSecs);

    gSPDisplayList(gDisplayListHead++, dl_hud_img_begin);
    render_hud_tex_lut(GFX_DIMENSIONS_RECT_FROM_RIGHT_EDGE(81) + offset, 32 - lift,
                       hudLUT[GLYPH_APOSTROPHE], FALSE);
    render_hud_tex_lut(GFX_DIMENSIONS_RECT_FROM_RIGHT_EDGE(46) + offset, 32 - lift,
                       hudLUT[GLYPH_DOUBLE_QUOTE], FALSE);
    gSPDisplayList(gDisplayListHead++, dl_hud_img_end);
}

/**
 * Sets HUD status camera value depending of the actions
 * defined in update_camera_status.
 */
void set_hud_camera_status(s16 status) {
    s16 oldMode = sCameraHUD.status & CAM_STATUS_MODE_GROUP;
    s16 newMode = status & CAM_STATUS_MODE_GROUP;
    s32 cUpChanged = (sCameraHUD.status ^ status) & CAM_STATUS_C_UP;

    s32 cameraModeChanged = oldMode != newMode
                            && (oldMode == CAM_STATUS_MARIO || oldMode == CAM_STATUS_LAKITU)
                            && (newMode == CAM_STATUS_MARIO || newMode == CAM_STATUS_LAKITU);

    if (cUpChanged || cameraModeChanged) {
        sCameraRevealUpdates = HUD_REVEAL_UPDATES;
    }
    sCameraHUD.status = status;
}

static void render_hud_cap_timer(u8 alpha) {
    static const u8 secondsSuffix[] = { TEXT_HUD_CAP_SECONDS };
    u32 caps = gMarioState->flags & MARIO_SPECIAL_CAPS;
    u16 remaining = gMarioState->capTimer;
    u8 accentR, accentG, accentB;
    char secondsAscii[8];
    u8 secondsText[8];
    s32 digits;
    u16 peak = MAX(sCapTimerPeak, remaining);
    s32 peakSeconds = (peak + 29) / 30;
    s32 barDigits;
    if (peakSeconds >= 1000) {
        barDigits = 4;
    } else if (peakSeconds >= 100) {
        barDigits = 3;
    } else if (peakSeconds >= 10) {
        barDigits = 2;
    } else {
        barDigits = 1;
    }
    f32 fullBarWidth = barDigits * 7 + 8;
    f32 barFraction;
    s16 unitsX = GFX_DIMENSIONS_FROM_LEFT_EDGE(60) + game_options_hud_inset();
#ifdef INPUT_DISPLAY
    if (input_display_enabled()) {
        // Keep the full timer container centered beneath the health meter as digits disappear.
        unitsX = HUD_POWER_METER_X + sHudEdgeX + (s16) (fullBarWidth / 2) - 8;
    }
#endif
    // The pause shortcuts occupy both bottom rows, even without the controller.
    s16 y = gMenuMode == MENU_MODE_RENDER_PAUSE_SCREEN ? 46 : 22 - sHudEdgeY;

    if (remaining == 0 || caps == 0 || alpha == 0) {
        return;
    }

    // Urgency follows the shared timer, independently of which cap is active.
    if (remaining <= HUD_CAP_RED_START_FRAMES) {
        barFraction = (f32) remaining / HUD_CAP_RED_START_FRAMES;
        accentR = 255;
        accentG = 80;
        accentB = 80;
    } else if (remaining <= HUD_CAP_GREEN_END_FRAMES) {
        barFraction = (f32) (remaining - (HUD_CAP_RED_START_FRAMES + 1))
                      / (HUD_CAP_GREEN_END_FRAMES - (HUD_CAP_RED_START_FRAMES + 1));
        accentR = 255;
        accentG = 224;
        accentB = 96;
    } else {
        barFraction = (f32) (remaining - HUD_CAP_GREEN_END_FRAMES)
                      / (MAX(peak, HUD_CAP_GREEN_END_FRAMES + 1) - HUD_CAP_GREEN_END_FRAMES);
        accentR = 128;
        accentG = 255;
        accentB = 128;
    }
    sprintf(secondsAscii, "%d", (remaining + 29) / 30);
    for (digits = 0; secondsAscii[digits] != '\0'; digits++) {
        secondsText[digits] = secondsAscii[digits] - '0';
    }
    secondsText[digits] = DIALOG_CHAR_TERMINATOR;

    // Underline just the countdown, leaving the white digits intact.
    gDPPipeSync(gDisplayListHead++);
    gDPSetEnvColor(gDisplayListHead++, accentR, accentG, accentB, alpha);
    create_dl_translation_matrix(MENU_MTX_PUSH, unitsX + 8 - fullBarWidth, y - 2, 0);
    create_dl_scale_matrix(MENU_MTX_NOPUSH, fullBarWidth * barFraction / 130.0f, 2.0f / 80.0f, 1.0f);
    gSPDisplayList(gDisplayListHead++, dl_draw_text_bg_box);
    gSPPopMatrix(gDisplayListHead++, G_MTX_MODELVIEW);

    gSPDisplayList(gDisplayListHead++, dl_ia_text_begin);
    // Share shadow/foreground state between the countdown and suffix.
    for (s32 pass = 0; pass < 2; pass++) {
        s16 offset = pass == 0 ? 1 : 0;
        gDPPipeSync(gDisplayListHead++);
        if (pass == 0) {
            gDPSetEnvColor(gDisplayListHead++, 0, 0, 0, 192 * alpha / 255);
        } else {
            gDPSetEnvColor(gDisplayListHead++, 255, 255, 255, alpha);
        }
        print_generic_string(unitsX - digits * 7 + offset, y - offset, secondsText);
        print_generic_string(unitsX + 2 + offset, y - offset, secondsSuffix);
    }
    gSPDisplayList(gDisplayListHead++, dl_ia_text_end);
}

/**
 * Renders camera HUD glyphs using a table list, depending of
 * the camera status called, a defined glyph is rendered.
 */
// Includes three CI8 texture loads, palette state, alpha changes and the list terminator.
#define CAMERA_HUD_MAX_COMMANDS 48

extern const Gfx dl_hud_camera_palette[];

static void render_indexed_camera_icon(s32 x, s32 y, const Texture *texture, s32 size,
                                       s32 translucent) {
    gDPPipeSync(gDisplayListHead++);
    gDPLoadTextureBlock(gDisplayListHead++, texture, G_IM_FMT_CI, G_IM_SIZ_8b, size, size, 0,
                        G_TX_CLAMP, G_TX_CLAMP, 0, 0, 0, 0);
    gSPTextureRectangle(gDisplayListHead++, x << 2, y << 2, (x + size - 1) << 2, (y + size - 1) << 2,
                        G_TX_RENDERTILE, 0, 0, (translucent ? 1 : 4) << 10, 1 << 10);
}

void render_hud_camera_status(u8 alpha) {
    Texture **cameraLUT = segmented_to_virtual(main_hud_camera_lut);
    // Reserve the bottom row for red coins and shortcuts during pause.
    s32 inset = gMenuMode == MENU_MODE_RENDER_PAUSE_SCREEN ? 0 : game_options_hud_inset();
    s32 x = GFX_DIMENSIONS_RECT_FROM_RIGHT_EDGE(HUD_CAMERA_X) + (sHudEdgeY ? 16 : 0) - inset;
    s32 y = sHudEdgeY && !inset && gMenuMode != MENU_MODE_RENDER_PAUSE_SCREEN ? 216 : 172;
    s32 translucent = alpha != 255;

    if (sCameraHUD.status == CAM_STATUS_NONE) {
        return;
    }

    Gfx *frameHead = gDisplayListHead;
#ifdef TARGET_N64
    // Keep writable command storage independent of the previous graphics task.
    static struct CameraHudList {
        ALIGNED16 Gfx commands[CAMERA_HUD_MAX_COMMANDS];
        s32 x, y;
        s16 status;
        u8 alpha, valid;
    } lists[ARRAY_COUNT(gGfxPools)];
    struct CameraHudList *cache = &lists[gGfxPool - gGfxPools];
    if (cache->valid && cache->x == x && cache->y == y && cache->status == sCameraHUD.status
        && cache->alpha == alpha) {
        gSPDisplayList(gDisplayListHead++, VIRTUAL_TO_PHYSICAL(cache->commands));
        return;
    }
    cache->x = x;
    cache->y = y;
    cache->status = sCameraHUD.status;
    cache->alpha = alpha;
    cache->valid = TRUE;
    gDisplayListHead = cache->commands;
#endif

    gSPDisplayList(gDisplayListHead++, dl_hud_img_begin);
    if (translucent) {
        gDPPipeSync(gDisplayListHead++);
        gDPSetCycleType(gDisplayListHead++, G_CYC_1CYCLE);
        gDPSetAlphaCompare(gDisplayListHead++, G_AC_NONE);
        gDPSetCombineMode(gDisplayListHead++, G_CC_FADEA, G_CC_FADEA);
        gDPSetRenderMode(gDisplayListHead++, G_RM_AA_XLU_SURF, G_RM_AA_XLU_SURF2);
        gDPSetEnvColor(gDisplayListHead++, 255, 255, 255, alpha);
    }
    gDPPipeSync(gDisplayListHead++);
    gSPDisplayList(gDisplayListHead++, dl_hud_camera_palette);
    render_indexed_camera_icon(x, y, cameraLUT[GLYPH_CAM_CAMERA], 16, translucent);

    switch (sCameraHUD.status & CAM_STATUS_MODE_GROUP) {
        case CAM_STATUS_MARIO:
            gDPPipeSync(gDisplayListHead++);
            gDPSetTextureLUT(gDisplayListHead++, G_TT_NONE);
            render_hud_tex_lut(x + 16, y, cameraLUT[GLYPH_CAM_MARIO_HEAD], translucent);
            gDPPipeSync(gDisplayListHead++);
            gDPSetTextureLUT(gDisplayListHead++, G_TT_RGBA16);
            break;
        case CAM_STATUS_LAKITU:
            render_indexed_camera_icon(x + 16, y, cameraLUT[GLYPH_CAM_LAKITU_HEAD], 16, translucent);
            break;
        case CAM_STATUS_FIXED:
            render_indexed_camera_icon(x + 16, y, cameraLUT[GLYPH_CAM_FIXED], 16, translucent);
            break;
    }

    switch (sCameraHUD.status & CAM_STATUS_C_MODE_GROUP) {
        case CAM_STATUS_C_DOWN:
            render_indexed_camera_icon(x + 4, y + 16, cameraLUT[GLYPH_CAM_ARROW_DOWN], 8, translucent);
            break;
        case CAM_STATUS_C_UP:
            render_indexed_camera_icon(x + 4, y - 8, cameraLUT[GLYPH_CAM_ARROW_UP], 8, translucent);
            break;
    }

    gDPPipeSync(gDisplayListHead++);
    gDPSetTextureLUT(gDisplayListHead++, G_TT_NONE);
    gSPDisplayList(gDisplayListHead++, dl_hud_img_end);
    if (translucent) {
        gDPSetEnvColor(gDisplayListHead++, 255, 255, 255, 255);
    }
#ifdef TARGET_N64
    gSPEndDisplayList(gDisplayListHead++);
    gDisplayListHead = frameHead;
    gSPDisplayList(gDisplayListHead++, VIRTUAL_TO_PHYSICAL(cache->commands));
#else
    (void) frameHead;
#endif
}

static u8 hud_star_exit_alpha(u8 counterAlpha, s32 showHud) {
    if (!showHud) {
        return 0;
    }
    if (sCurrPlayMode == PLAY_MODE_CHANGE_LEVEL
        || (sWarpDest.type != WARP_TYPE_NOT_WARPING && (sWarpDest.arg & WARP_FLAG_EXIT_COURSE))
        || sDelayedWarpOp == WARP_OP_STAR_EXIT || sDelayedWarpOp == WARP_OP_DEATH
        || sDelayedWarpOp == WARP_OP_GAME_OVER) {
        return 255;
    }
    u32 action = gMarioState->action;
    if (action == ACT_STAR_DANCE_EXIT
        || ((action == ACT_STAR_DANCE_WATER || action == ACT_FALL_AFTER_STAR_GRAB)
            && !(gMarioState->actionArg & 1))) {
        return 255;
    }
    return counterAlpha;
}

/**
 * Render the enabled HUD elements. The cannon reticle requires both the
 * aiming view and control of the cannon.
 */
void render_hud(void) {
    if (gOptionsMenu.open
        || (gMenuMode == MENU_MODE_RENDER_PAUSE_SCREEN && pause_statistics_is_open())) {
        return;
    }
    s16 hudDisplayFlags = gHudDisplay.flags;
    s32 visibility = game_options_get(GO_HUD);
    s32 showHud = visibility != 2;
    s32 paused = gCameraMovementFlags & CAM_MOVE_PAUSE_SCREEN;
    s32 edges = game_options_get(GO_REMOVE_HUD_OVERSCAN);
    sHudEdgeX = hud_counter_offset_x();
    sHudEdgeY = edges ? 12 : 0;
    u8 counterAlpha = showHud ? (paused || visibility == 0 ? 255 : sCounterAlpha) : 0;
    u8 cameraAlpha = showHud ? (paused || visibility == 0 ? 255 : sCameraAlpha) : 0;

    if (hudDisplayFlags == HUD_DISPLAY_NONE) {
        sPowerMeterHUD.animation = POWER_METER_HIDDEN;
        sPowerMeterStoredHealth = 8;
        sPowerMeterVisibleTimer = 0;
#ifdef BREATH_METER
        sBreathMeterHUD.animation = BREATH_METER_HIDDEN;
        sBreathMeterStoredValue = 8;
        sBreathMeterVisibleTimer = 0;
#endif
    } else {
#ifdef VERSION_EU
        // basically create_dl_ortho_matrix but guOrtho screen width is different
        Mtx *mtx = alloc_display_list(sizeof(*mtx));

        if (mtx == NULL) {
            return;
        }

        create_dl_identity_matrix();
        guOrtho(mtx, -16.0f, SCREEN_WIDTH + 16, 0, SCREEN_HEIGHT, -10.0f, 10.0f, 1.0f);
        gSPPerspNormalize(gDisplayListHead++, 0xFFFF);
        gSPMatrix(gDisplayListHead++, VIRTUAL_TO_PHYSICAL(mtx),
                  G_MTX_PROJECTION | G_MTX_MUL | G_MTX_NOPUSH);
#else
        create_dl_ortho_matrix();
#endif

        if (showHud && gCurrentArea != NULL && gCurrentArea->camera->mode == CAMERA_MODE_INSIDE_CANNON
            && gMarioState->action == ACT_IN_CANNON
            && gMarioState->actionState == ACT_STATE_IN_CANNON_READY) {
            render_hud_cannon_reticle();
        }

        print_text_set_alpha(counterAlpha);
#ifdef ENABLE_LIVES
        if ((hudDisplayFlags & HUD_DISPLAY_FLAG_LIVES) && counterAlpha) {
            render_hud_mario_lives();
        }
#endif

        if (showHud && (hudDisplayFlags & HUD_DISPLAY_FLAG_COIN_COUNT)) {
            u8 badges = game_timing_runtime_no_exit_badges();
            if (badges) {
                // Put the tally and earned badges on a row with room for every badge.
                player_stats_menu_draw_badges(badges, HUD_BADGES_X + 72 + sHudEdgeX,
                                              HUD_BADGES_TOP - sHudEdgeY, 255, 2);
                print_text_set_alpha(255);
                render_hud_coins(HUD_BADGES_X + sHudEdgeX,
                                 SCREEN_HEIGHT - 17 - HUD_BADGES_TOP + sHudEdgeY);
                print_text_set_alpha(counterAlpha);
            } else if (counterAlpha) {
                render_hud_coins(HUD_COINS_X + hud_tally_offset_x(), HUD_TOP_Y + sHudEdgeY);
            }
        }

        if (hudDisplayFlags & HUD_DISPLAY_FLAG_STAR_COUNT) {
            u8 starAlpha = hud_star_exit_alpha(counterAlpha, showHud);
            if (starAlpha != 0) {
                render_hud_stars(starAlpha);
                print_text_set_alpha(counterAlpha);
            }
        }

        if ((hudDisplayFlags & HUD_DISPLAY_FLAG_KEYS) && counterAlpha) {
            render_hud_keys();
        }
        print_text_set_alpha(255);

#ifdef BREATH_METER
        if (hudDisplayFlags & HUD_DISPLAY_FLAG_BREATH_METER) {
            render_hud_breath_meter();
        }
#endif

        if (hudDisplayFlags & HUD_DISPLAY_FLAG_CAMERA_AND_POWER) {
            render_hud_power_meter();
            if (cameraAlpha) {
                render_hud_camera_status(cameraAlpha);
            }
        }

        if (showHud && (hudDisplayFlags & HUD_DISPLAY_FLAG_TIMER)) {
            render_hud_timer();
        }

        render_hud_cap_timer(showHud ? (paused || visibility == 0 ? 255 : sCapTimerAlpha) : 0);
        game_timing_render_hud(showHud ? 255 : 0, showHud ? game_timing_visible_badges() : 0);
        if (showHud && game_options_get(GO_DISPLAY_FPS)) {
            s32 x = GFX_DIMENSIONS_RECT_FROM_RIGHT_EDGE(76) + sHudEdgeX;
            s32 y = 40;
            if (hudDisplayFlags & HUD_DISPLAY_FLAG_TIMER) {
                y = 61 - (gMenuMode == MENU_MODE_RENDER_PAUSE_SCREEN ? HUD_PAUSE_RACE_SHIFT : 0);
            }
            y -= sHudEdgeY;
#ifdef PUPPYPRINT
            print_set_envcolour(255, 255, 255, 255);
            print_fps(x, y);
#else
            print_fps(x, SCREEN_HEIGHT - y);
#endif
        }

#ifdef VANILLA_STYLE_CUSTOM_DEBUG
        if (gCustomDebugMode) {
            render_debug_mode();
        }
#endif
    }
}
