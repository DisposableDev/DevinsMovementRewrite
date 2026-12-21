#include <ultra64.h>

#include "config.h"

#ifdef INPUT_DISPLAY

#include "sm64.h"
#include "string.h"
#include "buffers/buffers.h"
#include "gfx_dimensions.h"
#include "engine/math_util.h"
#include "game_init.h"
#include "hud.h"
#include "input_display.h"
#include "game_options_menu.h"
#include "game_options.h"
#include "game_options_input.h"
#include "input_history.h"
#include "puppyprint.h"

struct InputDisplaySprite {
    const Texture *texture;
    u16 width;
    u16 height;
};

struct InputDisplayAtlasSprite {
    u8 atlasX, atlasY;
};

struct InputDisplayButtonSprite {
    const struct InputDisplaySprite *original;
    u8 page, atlasX, atlasY;
};

#include "input_display_assets.inc.c"
#include "input_display_indexed.inc.c"

static const struct InputDisplaySprite *const sStickArrows[8] = {
    &sInputDisplayArrow0, &sInputDisplayArrow1, &sInputDisplayArrow2, &sInputDisplayArrow3,
    &sInputDisplayArrow4, &sInputDisplayArrow5, &sInputDisplayArrow6, &sInputDisplayArrow7,
};

static const struct InputDisplayAtlasSprite *const sAtlasStickArrows[8] = {
    &sInputDisplayAtlasArrow0, &sInputDisplayAtlasArrow1, &sInputDisplayAtlasArrow2,
    &sInputDisplayAtlasArrow3, &sInputDisplayAtlasArrow4, &sInputDisplayAtlasArrow5,
    &sInputDisplayAtlasArrow6, &sInputDisplayAtlasArrow7,
};
static const struct InputDisplaySprite *const sDirections[4] = {
    &sInputDisplayDirection0,
    &sInputDisplayDirection1,
    &sInputDisplayDirection2,
    &sInputDisplayDirection3,
};

static const struct InputDisplayAtlasSprite *const sAtlasDirections[4] = {
    &sInputDisplayAtlasDirection0,
    &sInputDisplayAtlasDirection1,
    &sInputDisplayAtlasDirection2,
    &sInputDisplayAtlasDirection3,
};
static const struct InputDisplaySprite *const sCDirections[4] = {
    &sInputDisplayCDirection0,
    &sInputDisplayCDirection1,
    &sInputDisplayCDirection2,
    &sInputDisplayCDirection3,
};

static const struct InputDisplayAtlasSprite *const sAtlasCDirections[4] = {
    &sInputDisplayAtlasCDirection0,
    &sInputDisplayAtlasCDirection1,
    &sInputDisplayAtlasCDirection2,
    &sInputDisplayAtlasCDirection3,
};
static const struct InputDisplaySprite *const sCountDigits[10] = {
    &sInputDisplayCount0, &sInputDisplayCount1, &sInputDisplayCount2, &sInputDisplayCount3,
    &sInputDisplayCount4, &sInputDisplayCount5, &sInputDisplayCount6, &sInputDisplayCount7,
    &sInputDisplayCount8, &sInputDisplayCount9,
};

static const struct InputDisplayAtlasSprite *const sAtlasCountDigits[10] = {
    &sInputDisplayAtlasCount0, &sInputDisplayAtlasCount1, &sInputDisplayAtlasCount2,
    &sInputDisplayAtlasCount3, &sInputDisplayAtlasCount4, &sInputDisplayAtlasCount5,
    &sInputDisplayAtlasCount6, &sInputDisplayAtlasCount7, &sInputDisplayAtlasCount8,
    &sInputDisplayAtlasCount9,
};
static const char *const sInputLabels[INPUT_HISTORY_CHANNELS] = {
    [INPUT_STICK] = "",   [INPUT_D_UP] = "D", [INPUT_D_RIGHT] = "D", [INPUT_D_DOWN] = "D",
    [INPUT_D_LEFT] = "D", [INPUT_B] = "B",    [INPUT_L] = "L",       [INPUT_START] = "S",
    [INPUT_A] = "A",      [INPUT_C_UP] = "C", [INPUT_C_RIGHT] = "C", [INPUT_C_DOWN] = "C",
    [INPUT_C_LEFT] = "C", [INPUT_Z] = "Z",    [INPUT_R] = "R",
};
static const u8 sInputColors[INPUT_HISTORY_CHANNELS][3] = {
    [INPUT_STICK] = { 255, 255, 255 },   [INPUT_D_UP] = { 208, 208, 208 },
    [INPUT_D_RIGHT] = { 208, 208, 208 }, [INPUT_D_DOWN] = { 208, 208, 208 },
    [INPUT_D_LEFT] = { 208, 208, 208 },  [INPUT_B] = { 56, 255, 88 },
    [INPUT_L] = { 208, 208, 208 },       [INPUT_START] = { 255, 80, 80 },
    [INPUT_A] = { 96, 152, 255 },        [INPUT_C_UP] = { 255, 255, 0 },
    [INPUT_C_RIGHT] = { 255, 255, 0 },   [INPUT_C_DOWN] = { 255, 255, 0 },
    [INPUT_C_LEFT] = { 255, 255, 0 },    [INPUT_Z] = { 208, 208, 208 },
    [INPUT_R] = { 208, 208, 208 },
};

static struct InputHistory sInputHistory;
static f32 sInputStickX;
static f32 sInputStickY;
static f32 sInputStickMagnitude;
static u16 sStickAngleBinary;
// Hundredths of a percent from the deadzone-adjusted stick magnitude.
static u16 sStickPowerPercent100;

struct InputDisplayEntryLayout {
    u8 count, rows;
    u8 channels[INPUT_HISTORY_CHANNELS];
};

struct InputDisplayFinishedEntry {
    struct InputDisplayEntryLayout layout;
    u8 ready;
    s16 countOffset[INPUT_HISTORY_CHANNELS];
    char text[INPUT_HISTORY_CHANNELS][INPUT_HISTORY_COUNT_TEXT_SIZE];
};
static struct InputDisplayFinishedEntry *sFinishedEntries;

u32 input_display_finished_cache_size(void) {
    return sizeof(*sFinishedEntries) * INPUT_HISTORY_LENGTH;
}

void input_display_set_finished_cache(void *entries) {
    sFinishedEntries = entries;
    if (sFinishedEntries != NULL) {
        bzero(sFinishedEntries, input_display_finished_cache_size());
    }
}

s32 input_display_enabled(void) {
    return game_options_get(GO_INPUT_DISPLAY) || game_options_get(GO_CONTROLLER_DISPLAY);
}

// The pause capture and the drawn controller must use the same vertical placement.
static inline s32 input_display_housing_offset(s32 mini, s32 edges, s32 numbers) {
    s32 offset = -8;
    if (edges) {
        offset = numbers ? 4 : 13;
    }
    if (numbers) {
        offset -= STICK_READOUT_HEIGHT;
        if (mini) {
            offset -= 6;
        }
    }
    return offset;
}

static s32 input_display_housing_top(s32 controller) {
    s32 edges = game_options_get(GO_REMOVE_HUD_OVERSCAN);
    s32 numbers = game_options_get(GO_CONTROLLER_NUMBERS);
    s32 mini = controller == 2;
    return (mini ? 192 : 158) + input_display_housing_offset(mini, edges, numbers);
}

s32 input_display_background_top(void) {
    if (game_options_get(GO_INPUT_DISPLAY)) {
        return game_options_get(GO_REMOVE_HUD_OVERSCAN) ? 0 : 14;
    }
    s32 controller = game_options_get(GO_CONTROLLER_DISPLAY);
    return controller ? input_display_housing_top(controller) : SCREEN_HEIGHT;
}

s32 input_display_background_right(void) {
    s32 controller = game_options_get(GO_CONTROLLER_DISPLAY);
    s32 edges = game_options_get(GO_REMOVE_HUD_OVERSCAN);
    if (controller && game_options_get(GO_CONTROLLER_NUMBERS)) {
        return INPUT_DISPLAY_BACKGROUND_WIDTH;
    }
    if (game_options_get(GO_INPUT_DISPLAY) || controller == 1) {
        return edges ? 106 : 116;
    }
    return edges ? 50 : 79;
}

s32 input_display_history_cache_enabled(void) {
    return game_options_get(GO_INPUT_DISPLAY);
}

void input_display_update(const struct Controller *controller) {
    u8 sector = INPUT_STICK_NEUTRAL;

    sInputStickX = controller->stickX;
    sInputStickY = controller->stickY;
    sInputStickMagnitude = controller->stickMag;
    sStickAngleBinary = sInputStickMagnitude > 0.0f ? (u16) atan2s(sInputStickX, sInputStickY) : 0;
    if (controller->rawStickX || controller->rawStickY) {
        // History also records physical input inside the movement deadzone.
        u16 rawAngle = (u16) atan2s(controller->rawStickX, controller->rawStickY);
        sector = ((rawAngle + 0x1000) >> 13) & 7;
    }
    sStickPowerPercent100 = (u16) (controller->stickMag * (10000.0f / 64.0f) + 0.5f);
    input_history_update(&sInputHistory, controller->buttonDown, sector);
    if (sFinishedEntries != NULL) {
        sFinishedEntries[sInputHistory.head].ready = FALSE;
    }
}

static s32 input_display_left(void) {
    // The bracket and large housing begin six pixels after this origin.
    return GFX_DIMENSIONS_RECT_FROM_LEFT_EDGE((game_options_get(GO_REMOVE_HUD_OVERSCAN) ? 0 : 16) - 6);
}

enum InputDisplayTextureMode {
    INPUT_TEXTURE_UNSET,
    INPUT_TEXTURE_RGBA,
    INPUT_TEXTURE_HISTORY,
    INPUT_TEXTURE_DIGITS,
    INPUT_TEXTURE_CONTROLLER,
    INPUT_TEXTURE_BUTTONS,
};

static enum InputDisplayTextureMode sInputTextureMode;
static const struct InputDisplaySprite *sInputLoadedSprite;
static s32 sInputDisplayLeft;
static s32 sHistoryLabelCount;
static s32 sHistoryGlyphsCached;
// Each graphics pool owns its list until the graphics task completes.
static struct InputHistoryGlyphs *sHistoryGlyphs;
static struct InputHistoryDigitCommands *sHistoryDigitCommands;
// Each visible input has one count and at most one outline label.
static struct OutlineLabel sHistoryLabels[INPUT_HISTORY_DIGIT_RUNS];

void input_display_set_history_cache(struct InputHistoryGlyphs *glyphs,
                                     struct InputHistoryDigitCommands *digits) {
    sHistoryGlyphs = glyphs;
    sHistoryDigitCommands = digits;
    if (glyphs != NULL) {
        for (s32 pool = 0; pool < ARRAY_COUNT(gGfxPools); pool++) {
            glyphs[pool].ready = FALSE;
        }
    }
    if (digits != NULL) {
        for (s32 i = 0; i < INPUT_HISTORY_DIGIT_RUNS; i++) {
            digits[i].length = 0;
        }
    }
}

static void input_display_reset_sprites(void) {
    if (sInputTextureMode >= INPUT_TEXTURE_HISTORY) {
        gDPPipeSync(gDisplayListHead++);
        gDPSetTextureLUT(gDisplayListHead++, G_TT_NONE);
    }
    sInputTextureMode = INPUT_TEXTURE_UNSET;
    sInputLoadedSprite = NULL;
}

static void input_display_sprite_state(enum InputDisplayTextureMode mode) {
    if (sInputTextureMode == mode) {
        return;
    }

    Gfx *dl = gDisplayListHead;
    gDPPipeSync(dl++);
    gDPSetCycleType(dl++, G_CYC_1CYCLE);
    gDPSetTexturePersp(dl++, G_TP_NONE);
    gDPSetTextureFilter(dl++, G_TF_POINT);
    gDPSetTextureLUT(dl++, mode == INPUT_TEXTURE_RGBA ? G_TT_NONE : G_TT_RGBA16);
    gDPSetRenderMode(dl++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
    gDPSetCombineLERP(dl++, TEXEL0, 0, ENVIRONMENT, 0, TEXEL0, 0, ENVIRONMENT, 0, TEXEL0, 0,
                      ENVIRONMENT, 0, TEXEL0, 0, ENVIRONMENT, 0);
    if (mode == INPUT_TEXTURE_HISTORY) {
        gDPLoadTLUT_pal16(dl++, 0, sInputDisplayHistoryPalette);
        gDPLoadTextureBlock_4b(dl++, sInputDisplayHistoryAtlas, G_IM_FMT_CI,
                               INPUT_DISPLAY_HISTORY_ATLAS_WIDTH, INPUT_DISPLAY_HISTORY_ATLAS_HEIGHT, 0,
                               G_TX_CLAMP, G_TX_CLAMP, 0, 0, 0, 0);
    } else if (mode == INPUT_TEXTURE_DIGITS) {
        gDPLoadTLUT_pal16(dl++, 0, sInputDisplayDigitsPalette);
        gDPLoadTextureBlock_4b(dl++, sInputDisplayDigitsAtlas, G_IM_FMT_CI,
                               INPUT_DISPLAY_DIGITS_ATLAS_WIDTH, INPUT_DISPLAY_DIGITS_ATLAS_HEIGHT, 0,
                               G_TX_CLAMP, G_TX_CLAMP, 0, 0, 0, 0);
    } else if (mode == INPUT_TEXTURE_BUTTONS) {
        gDPLoadTLUT(dl++, ARRAY_COUNT(sInputDisplayButtonPalette), 256, sInputDisplayButtonPalette);
    } else if (mode == INPUT_TEXTURE_CONTROLLER) {
        gDPLoadTLUT(dl++, ARRAY_COUNT(sInputDisplayControllerPalette), 256,
                    sInputDisplayControllerPalette);
    }
    gDisplayListHead = dl;
    sInputTextureMode = mode;
    sInputLoadedSprite = NULL;
}

static void input_display_sprite(const struct InputDisplaySprite *sprite, s32 x, s32 y, s32 width,
                                 s32 height) {
    input_display_sprite_state(INPUT_TEXTURE_RGBA);
    Gfx *dl = gDisplayListHead;
    x += sInputDisplayLeft;
    y -= 2;
    if (sprite->width <= 64 && sprite->height <= 32 && x >= 0 && y >= 0 && width > 0 && height > 0) {
        if (sInputLoadedSprite != sprite) {
            u32 line = (sprite->width * 4 + 14) >> 4;
            u32 right = (sprite->width - 1) << G_TEXTURE_IMAGE_FRAC;
            u32 bottom = (sprite->height - 1) << G_TEXTURE_IMAGE_FRAC;
            gDPPipeSync(dl++);
            gDPSetTextureImage(dl++, G_IM_FMT_RGBA, G_IM_SIZ_16b, sprite->width, sprite->texture);
            gDPSetTile(dl++, G_IM_FMT_RGBA, G_IM_SIZ_16b, line, 0, 0, 0, 0, 0, 0, 0, 0, 0);
            gDPLoadSync(dl++);
            gDPLoadTile(dl++, 0, 0, 0, right, bottom);
            gDPSetTile(dl++, G_IM_FMT_RGBA, G_IM_SIZ_16b, line, 0, 0, 0, G_TX_CLAMP, 0, 0, G_TX_CLAMP,
                       0, 0);
            gDPSetTileSize(dl++, 0, 0, 0, right, bottom);
            sInputLoadedSprite = sprite;
        }
        u32 dsdx = width == sprite->width ? 1024u : (1024u * sprite->width + width / 2) / width;
        u32 dtdy = height == sprite->height ? 1024u : (1024u * sprite->height + height / 2) / height;
        gSPTextureRectangle(dl++, x << 2, y << 2, (x + width) << 2, (y + height) << 2, G_TX_RENDERTILE,
                            0, 0, dsdx, dtdy);
        gDisplayListHead = dl;
        return;
    }
    gDisplayListHead = dl;
    sInputLoadedSprite = NULL;
    draw_sprite(&gDisplayListHead, sprite->texture, G_IM_FMT_RGBA, G_IM_SIZ_16b, FALSE, sprite->width,
                sprite->height, x, y, width, height);
}

static void input_display_atlas_sprite(const struct InputDisplayAtlasSprite *sprite,
                                       const struct InputDisplaySprite *original, s32 x, s32 y,
                                       enum InputDisplayTextureMode mode) {
    if (sInputDisplayLeft + x < 0 || y < 2) {
        input_display_sprite(original, x, y, original->width, original->height);
        return;
    }

    input_display_sprite_state(mode);
    x += sInputDisplayLeft;
    y -= 2;
    gSPTextureRectangle(gDisplayListHead++, x << 2, y << 2, (x + original->width) << 2,
                        (y + original->height) << 2, G_TX_RENDERTILE, sprite->atlasX << 5,
                        sprite->atlasY << 5, 1024, 1024);
}

STATIC_ASSERT(INPUT_DISPLAY_BASE_CI8_STRIP_ROWS == 19
                  && sizeof(sInputDisplayBaseCI8) == INPUT_DISPLAY_BASE_CI8_STRIDE * 69,
              "Large controller housing list geometry changed");
STATIC_ASSERT(INPUT_DISPLAY_MINI_BASE_CI8_STRIP_ROWS == 35
                  && sizeof(sInputDisplayMiniBaseCI8) == INPUT_DISPLAY_MINI_BASE_CI8_STRIDE * 35,
              "Mini controller housing list geometry changed");

// Static SDK texture-load macros require constant-expression MIN/MAX.
#pragma push_macro("MIN")
#pragma push_macro("MAX")
#undef MIN
#undef MAX
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

#define CONTROLLER_HOUSING_STRIP(pixels, stride, width, x, y, row, height)                             \
    gsDPPipeSync(),                                                                                    \
        gsDPLoadTextureBlock(pixels + (row) * (stride), G_IM_FMT_CI, G_IM_SIZ_8b, stride, height, 0,   \
                             G_TX_CLAMP, G_TX_CLAMP, 0, 0, 0, 0),                                      \
        gsSPTextureRectangle((x) * 4, ((y) + (row)) * 4, ((x) + (width)) * 4,                          \
                             ((y) + (row) + (height)) * 4, G_TX_RENDERTILE, 0, 0, 1024, 1024)

#define LARGE_HOUSING_LIST(name, x, y)                                                                 \
    ALIGNED8 static const Gfx name[] = {                                                               \
        CONTROLLER_HOUSING_STRIP(sInputDisplayBaseCI8, INPUT_DISPLAY_BASE_CI8_STRIDE, 100, x, y, 0,    \
                                 19),                                                                  \
        CONTROLLER_HOUSING_STRIP(sInputDisplayBaseCI8, INPUT_DISPLAY_BASE_CI8_STRIDE, 100, x, y, 19,   \
                                 19),                                                                  \
        CONTROLLER_HOUSING_STRIP(sInputDisplayBaseCI8, INPUT_DISPLAY_BASE_CI8_STRIDE, 100, x, y, 38,   \
                                 19),                                                                  \
        CONTROLLER_HOUSING_STRIP(sInputDisplayBaseCI8, INPUT_DISPLAY_BASE_CI8_STRIDE, 100, x, y, 57,   \
                                 12),                                                                  \
        gsSPEndDisplayList(),                                                                          \
    }

#define MINI_HOUSING_LIST(name, x, y)                                                                  \
    ALIGNED8 static const Gfx name[] = {                                                               \
        CONTROLLER_HOUSING_STRIP(sInputDisplayMiniBaseCI8, INPUT_DISPLAY_MINI_BASE_CI8_STRIDE, 50, x,  \
                                 y, 0, 35),                                                            \
        gsSPEndDisplayList(),                                                                          \
    }

LARGE_HOUSING_LIST(sLargeHousingInset, 16, 150);
LARGE_HOUSING_LIST(sLargeHousingInsetPaired, 16, 138);
LARGE_HOUSING_LIST(sLargeHousingEdge, 0, 171);
LARGE_HOUSING_LIST(sLargeHousingEdgeNumbers, 0, 162);
LARGE_HOUSING_LIST(sLargeHousingEdgePaired, 0, 150);
MINI_HOUSING_LIST(sMiniHousingInset, 29, 184);
MINI_HOUSING_LIST(sMiniHousingInsetNumbers, 29, 178);
MINI_HOUSING_LIST(sMiniHousingInsetPaired, 29, 166);
MINI_HOUSING_LIST(sMiniHousingEdge, 0, 205);
MINI_HOUSING_LIST(sMiniHousingEdgeNumbers, 0, 190);
MINI_HOUSING_LIST(sMiniHousingEdgePaired, 0, 178);

#undef MINI_HOUSING_LIST
#undef LARGE_HOUSING_LIST
#undef CONTROLLER_HOUSING_STRIP
#pragma pop_macro("MAX")
#pragma pop_macro("MIN")

static const struct {
    u8 width, x, y;
    const Gfx *list;
} sInputDisplayHousingLists[] = {
    { 100, 16, 150, sLargeHousingInset },      { 100, 16, 138, sLargeHousingInsetPaired },
    { 100, 0, 171, sLargeHousingEdge },        { 100, 0, 162, sLargeHousingEdgeNumbers },
    { 100, 0, 150, sLargeHousingEdgePaired },  { 50, 29, 184, sMiniHousingInset },
    { 50, 29, 178, sMiniHousingInsetNumbers }, { 50, 29, 166, sMiniHousingInsetPaired },
    { 50, 0, 205, sMiniHousingEdge },          { 50, 0, 190, sMiniHousingEdgeNumbers },
    { 50, 0, 178, sMiniHousingEdgePaired },
};

static void input_display_controller_base(const struct InputDisplaySprite *original, const u8 *pixels,
                                          s32 stride, s32 stripRows, s32 x, s32 y) {
    if (sInputDisplayLeft + x < 0 || y < 2) {
        input_display_sprite(original, x, y, original->width, original->height);
        return;
    }

    input_display_sprite_state(INPUT_TEXTURE_CONTROLLER);
    x += sInputDisplayLeft;
    y -= 2;
    for (s32 i = 0; i < ARRAY_COUNT(sInputDisplayHousingLists); i++) {
        if (sInputDisplayHousingLists[i].width == original->width && sInputDisplayHousingLists[i].x == x
            && sInputDisplayHousingLists[i].y == y) {
            gSPDisplayList(gDisplayListHead++, sInputDisplayHousingLists[i].list);
            return;
        }
    }
    for (s32 row = 0; row < original->height; row += stripRows) {
        s32 height = MIN(stripRows, original->height - row);
        gDPPipeSync(gDisplayListHead++);
        gDPLoadTextureBlock(gDisplayListHead++, pixels + row * stride, G_IM_FMT_CI, G_IM_SIZ_8b, stride,
                            height, 0, G_TX_CLAMP, G_TX_CLAMP, 0, 0, 0, 0);
        gSPTextureRectangle(gDisplayListHead++, x << 2, (y + row) << 2, (x + original->width) << 2,
                            (y + row + height) << 2, G_TX_RENDERTILE, 0, 0, 1024, 1024);
    }
}

static void input_display_texture(const struct InputDisplaySprite *sprite, s32 x, s32 y) {
    input_display_sprite(sprite, x, y, sprite->width, sprite->height);
}

static struct InputHistoryDigitRun sHistoryDigitRuns[INPUT_HISTORY_DIGIT_RUNS];
static s32 sHistoryDigitRunCount;
static u32 sLastHold;
static s32 sHoldWidth;
static char sHoldText[INPUT_HISTORY_COUNT_TEXT_SIZE];

static void input_display_count(const char *text, s32 x, s32 y) {
    struct InputHistoryDigitRun *run = &sHistoryDigitRuns[sHistoryDigitRunCount++];
    run->x = x;
    run->y = y;
    char *digit = run->digits;
    while (*text != 0) {
        *digit++ = *text++;
    }
    *digit = 0;
}

static void input_display_draw_counts(void) {
    for (s32 i = 0; i < sHistoryDigitRunCount; i++) {
        const struct InputHistoryDigitRun *run = &sHistoryDigitRuns[i];
        s32 x = run->x;
        s32 y = run->y;
        const char *digit = run->digits;
        if (sInputDisplayLeft + x < 0 || y < 2) {
            while (*digit != 0) {
                s32 index = *digit++ - '0';
                input_display_atlas_sprite(sAtlasCountDigits[index], sCountDigits[index], x, y,
                                           INPUT_TEXTURE_DIGITS);
                x += 7;
            }
            continue;
        }
        input_display_sprite_state(INPUT_TEXTURE_DIGITS);
        x += sInputDisplayLeft;
        y -= 2;
        struct InputHistoryDigitCommands *cache =
            sHistoryDigitCommands != NULL ? &sHistoryDigitCommands[i] : NULL;
        if (cache != NULL && cache->length && cache->run.x == x && cache->run.y == y
            && strncmp(run->digits, cache->run.digits, sizeof(run->digits)) == 0) {
            bcopy(cache->commands, gDisplayListHead, cache->length * sizeof(Gfx));
            gDisplayListHead += cache->length;
            continue;
        }
        if (cache != NULL) {
            cache->run = *run;
            cache->run.x = x;
            cache->run.y = y;
        }
        Gfx *dl = gDisplayListHead;
        // The asset generator guarantees one size for all decimal digits.
        while (*digit != 0) {
            s32 index = *digit++ - '0';
            const struct InputDisplayAtlasSprite *sprite = sAtlasCountDigits[index];
            gSPTextureRectangle(dl++, x << 2, y << 2, (x + 8) << 2, (y + 12) << 2, G_TX_RENDERTILE,
                                sprite->atlasX << 5, sprite->atlasY << 5, 1024, 1024);
            x += 7;
        }
        if (cache != NULL) {
            cache->length = dl - gDisplayListHead;
            bcopy(gDisplayListHead, cache->commands, cache->length * sizeof(Gfx));
        }
        gDisplayListHead = dl;
    }
}

static void input_display_entry(const struct InputHistoryEntry *entry, u8 channel, s32 x, s32 countX,
                                s32 y, const struct InputDisplayFinishedEntry *finished, u8 index) {
    const u8 *color = sInputColors[channel];

    if (!sHistoryGlyphsCached) {
        if (channel == INPUT_STICK) {
            print_set_envcolour(color[0], color[1], color[2], 255);
            input_display_atlas_sprite(sAtlasStickArrows[entry->sector], sStickArrows[entry->sector],
                                       x - 1, y - 2, INPUT_TEXTURE_HISTORY);
        } else {
            if (channel == INPUT_A) {
                print_set_envcolour(color[0], color[1], color[2], 255);
                input_display_atlas_sprite(&sInputDisplayAtlasLabelA, &sInputDisplayLabelA, x, y,
                                           INPUT_TEXTURE_HISTORY);
            } else {
                sHistoryLabels[sHistoryLabelCount++] = (struct OutlineLabel){
                    sInputDisplayLeft + x,
                    y - 2,
                    sInputLabels[channel][0],
                    { color[0], color[1], color[2] },
                };
            }
            // Leave a clear pixel after the eight-pixel letter, including its outline.
            // Arrow colours are baked so their gray borders stay independent of the letter tint.
            print_set_envcolour(255, 255, 255, 255);
            if (channel >= INPUT_D_UP && channel <= INPUT_D_LEFT) {
                s32 index = channel - INPUT_D_UP;
                input_display_atlas_sprite(sAtlasDirections[index], sDirections[index], x + 9, y + 1,
                                           INPUT_TEXTURE_HISTORY);
            } else if (channel >= INPUT_C_UP && channel <= INPUT_C_LEFT) {
                s32 index = channel - INPUT_C_UP;
                input_display_atlas_sprite(sAtlasCDirections[index], sCDirections[index], x + 9, y + 1,
                                           INPUT_TEXTURE_HISTORY);
            }
        }
        print_set_envcolour(255, 255, 255, 255);
    }
    if (finished != NULL) {
        s32 left = MAX(x + 20, countX - finished->countOffset[index]);
        input_display_count(finished->text[index], left, y);
        return;
    }
    if (sLastHold != entry->held[channel]) {
        sLastHold = entry->held[channel];
        input_history_format_count(sLastHold, sHoldText);
        sHoldWidth = get_text_width(sHoldText, FONT_OUTLINE);
    }
    input_display_count(sHoldText, MAX(x + 20, countX - MAX(0, sHoldWidth - 14)), y);
}

static void input_display_bracket_stroke(s32 x, s32 y, s32 height) {
    if (sInputDisplayLeft + x < 0 || y < 2) {
        input_display_sprite(&sInputDisplayBracketVertical, x, y, 3, height);
        return;
    }
    input_display_sprite_state(INPUT_TEXTURE_HISTORY);
    x += sInputDisplayLeft;
    y -= 2;
    // The atlas stores one row. A zero T step repeats it for the whole stroke.
    gSPTextureRectangle(gDisplayListHead++, x << 2, y << 2, (x + 3) << 2, (y + height) << 2,
                        G_TX_RENDERTILE, sInputDisplayAtlasBracketVertical.atlasX << 5,
                        sInputDisplayAtlasBracketVertical.atlasY << 5, 1024, 0);
}

static void input_display_entry_layout(const struct InputHistoryEntry *entry,
                                       struct InputDisplayEntryLayout *layout) {
    layout->count = input_history_channels(entry, layout->channels);
    s32 twoColumns = layout->count > 3;
    for (u8 i = 0; i < layout->count && twoColumns; i++) {
        twoColumns = entry->held[layout->channels[i]] <= 999;
    }
    layout->rows = twoColumns ? (layout->count + 1) / 2 : MAX(1, layout->count);
}

static const struct InputDisplayFinishedEntry *
input_display_finished_entry(const struct InputHistoryEntry *entry,
                             struct InputDisplayFinishedEntry *scratch) {
    struct InputDisplayFinishedEntry *cached =
        sFinishedEntries == NULL ? scratch : &sFinishedEntries[entry - sInputHistory.entries];
    if (cached == scratch || !cached->ready) {
        input_display_entry_layout(entry, &cached->layout);
        for (u8 i = 0; i < cached->layout.count; i++) {
            input_history_format_count(entry->held[cached->layout.channels[i]], cached->text[i]);
            cached->countOffset[i] = MAX(0, get_text_width(cached->text[i], FONT_OUTLINE) - 14);
        }
        if (cached->layout.count == 0) {
            input_history_format_count(entry->neutralFrames, cached->text[0]);
        }
        cached->ready = TRUE;
    }
    return cached;
}

static s32 input_display_history_row_limit(s32 controller, s32 numbers) {
    if (controller == 0) {
        return 15;
    }
    return (controller == 2 ? 12 : 10) - numbers;
}

static s32 input_display_history_first_row(void) {
    return game_options_get(GO_REMOVE_HUD_OVERSCAN) ? 4 : 18;
}

void input_display_background_gap(s32 *top, s32 *bottom) {
    *top = 0;
    *bottom = 0;
    if (!game_options_get(GO_INPUT_DISPLAY)) {
        return;
    }
    // Both numeric layouts take two rows below the housing.
    s32 controller = game_options_get(GO_CONTROLLER_DISPLAY);
    s32 limit = input_display_history_row_limit(controller, game_options_get(GO_CONTROLLER_NUMBERS));
    s32 row = 0;
    for (s32 age = 0; age < sInputHistory.length; age++) {
        const struct InputHistoryEntry *entry = input_history_entry(&sInputHistory, age);
        struct InputDisplayEntryLayout current;
        s32 rows;
        if (age != 0 && sFinishedEntries != NULL) {
            rows = input_display_finished_entry(entry, NULL)->layout.rows;
        } else {
            input_display_entry_layout(entry, &current);
            rows = current.rows;
        }
        if (row + rows > limit) {
            break;
        }
        row += rows;
    }
    s32 gapTop = input_display_history_first_row() + row * (controller ? 13 : 14);
    s32 gapBottom = controller ? input_display_housing_top(controller) : SCREEN_HEIGHT;
    if (gapBottom - gapTop >= 16) {
        *top = gapTop;
        *bottom = gapBottom;
    }
}

static void input_display_history(s32 numbers) {
    s32 row = 0;
    s32 controller = game_options_get(GO_CONTROLLER_DISPLAY);
    s32 rowLimit = input_display_history_row_limit(controller, numbers);
    const s32 rowHeight = controller ? 13 : 14;
    const s32 firstRow = input_display_history_first_row();
    char frames[INPUT_HISTORY_COUNT_TEXT_SIZE];
    struct InputDisplayFinishedEntry scratch;

    print_set_envcolour(255, 255, 255, 255);
    for (u8 age = 0; age < sInputHistory.length; age++) {
        const struct InputHistoryEntry *entry = input_history_entry(&sInputHistory, age);
        const struct InputDisplayFinishedEntry *finished = NULL;
        struct InputDisplayEntryLayout current;
        const struct InputDisplayEntryLayout *layout = &current;
        if (age == 0) {
            input_display_entry_layout(entry, &current);
        } else {
            finished = input_display_finished_entry(entry, &scratch);
            layout = &finished->layout;
        }
        s32 rows = layout->rows;
        s32 y = firstRow + row * rowHeight;

        // Only show complete entries so a partial bracket cannot imply missing simultaneous inputs.
        if (row + rows > rowLimit) {
            break;
        }
        if (layout->count == 0) {
            if (!sHistoryGlyphsCached) {
                input_display_atlas_sprite(&sInputDisplayAtlasNeutral, &sInputDisplayNeutral, 13, y - 2,
                                           INPUT_TEXTURE_HISTORY);
            }
            const char *text = finished != NULL ? finished->text[0] : frames;
            if (finished == NULL) {
                input_history_format_count(entry->neutralFrames, frames);
            }
            // A ten-digit neutral count must end before the eligibility badges at x=112.
            input_display_count(text, entry->neutralFrames > 999 ? 28 : 42, y);
        } else {
            for (u8 input = 0; input < layout->count; input++) {
                s32 column = input / rows;
                input_display_entry(entry, layout->channels[input], 14 + column * 45, 42 + column * 44,
                                    y + (input % rows) * rowHeight, finished, input);
            }
        }
        if (layout->count > 1 && !sHistoryGlyphsCached) {
            input_display_bracket_stroke(6, y - 2, rows * rowHeight - 1);
            input_display_atlas_sprite(&sInputDisplayAtlasBracketCap, &sInputDisplayBracketCap, 6,
                                       y - 2, INPUT_TEXTURE_HISTORY);
            input_display_atlas_sprite(&sInputDisplayAtlasBracketCap, &sInputDisplayBracketCap, 6,
                                       y + rows * rowHeight - 6, INPUT_TEXTURE_HISTORY);
        }
        row += rows;
    }
}

static void input_display_draw_history(s32 numbers) {
    struct InputHistoryGlyphs *glyphs = NULL;
    u32 entryKeys[INPUT_HISTORY_LENGTH] = { 0 };
    s32 firstRow = input_display_history_first_row();
    s32 controller = game_options_get(GO_CONTROLLER_DISPLAY);
    sHistoryGlyphsCached = FALSE;
    if (sHistoryGlyphs != NULL) {
        for (u8 age = 0; age < sInputHistory.length; age++) {
            const struct InputHistoryEntry *entry = input_history_entry(&sInputHistory, age);
            // Button and stick identity give the glyphs. Durations affect only
            // the row arrangement when a hold crosses three decimal digits.
            u32 signature = 0x80000000u | ((u32) entry->sector << 16) | entry->buttons;
            if (age == 0) {
                for (u8 channel = 0; channel < INPUT_HISTORY_CHANNELS; channel++) {
                    if (entry->held[channel] > 999) {
                        signature |= 0x100000;
                        break;
                    }
                }
            } else {
                struct InputDisplayEntryLayout current;
                const struct InputDisplayEntryLayout *layout;
                if (sFinishedEntries != NULL) {
                    layout = &input_display_finished_entry(entry, NULL)->layout;
                } else {
                    input_display_entry_layout(entry, &current);
                    layout = &current;
                }
                if (layout->count > 3 && layout->rows == layout->count) {
                    signature |= 0x100000;
                }
            }
            entryKeys[age] = signature;
        }
        glyphs = &sHistoryGlyphs[gGfxPool - gGfxPools];
        sHistoryGlyphsCached = glyphs->ready && glyphs->left == sInputDisplayLeft
                               && glyphs->firstRow == firstRow && glyphs->controller == controller
                               && glyphs->numbers == numbers
                               && memcmp(glyphs->entryKeys, entryKeys, sizeof(entryKeys)) == 0;
    }
    Gfx *glyphStart = gDisplayListHead;
    input_display_history(numbers);
    if (sHistoryGlyphsCached) {
        gSPDisplayList(gDisplayListHead++, VIRTUAL_TO_PHYSICAL(glyphs->commands));
        gCurrEnvCol[0] = gCurrEnvCol[1] = gCurrEnvCol[2] = gCurrEnvCol[3] = 255;
        sInputTextureMode = INPUT_TEXTURE_UNSET;
        sInputLoadedSprite = NULL;
    } else {
        if (sHistoryLabelCount != 0) {
            input_display_reset_sprites();
            print_outline_labels(sHistoryLabels, sHistoryLabelCount);
        }
        s32 commands = gDisplayListHead - glyphStart;
        if (glyphs != NULL && commands < INPUT_HISTORY_GLYPH_COMMANDS) {
            bcopy(glyphStart, glyphs->commands, commands * sizeof(Gfx));
            gSPEndDisplayList(&glyphs->commands[commands]);
            bcopy(entryKeys, glyphs->entryKeys, sizeof(entryKeys));
            glyphs->left = sInputDisplayLeft;
            glyphs->firstRow = firstRow;
            glyphs->controller = controller;
            glyphs->numbers = numbers;
            glyphs->ready = TRUE;
        }
    }
    input_display_draw_counts();
}

struct InputDisplayButton {
    const struct InputDisplayButtonSprite *sprite;
    u16 mask;
    u8 x, y;
};

// Preserve draw order for simultaneous inputs at overlapping C- and D-pad positions.
static const struct InputDisplayButton sInputDisplayButtons[2][14] = {
    {
        { &sInputDisplayButtonShoulderL, L_TRIG, 16, 162 },
        { &sInputDisplayButtonShoulderR, R_TRIG, 70, 162 },
        { &sInputDisplayButtonStart, START_BUTTON, 49, 176 },
        { &sInputDisplayButtonB, B_BUTTON, 61, 189 },
        { &sInputDisplayButtonA, A_BUTTON, 74, 198 },
        { &sInputDisplayButtonZ, Z_TRIG, 49, 214 },
        { &sInputDisplayButtonC0, U_CBUTTONS, 78, 171 },
        { &sInputDisplayButtonD0, U_JPAD, 32, 190 },
        { &sInputDisplayButtonC1, R_CBUTTONS, 86, 179 },
        { &sInputDisplayButtonD1, R_JPAD, 32, 190 },
        { &sInputDisplayButtonC2, D_CBUTTONS, 78, 187 },
        { &sInputDisplayButtonD2, D_JPAD, 32, 190 },
        { &sInputDisplayButtonC3, L_CBUTTONS, 70, 179 },
        { &sInputDisplayButtonD3, L_JPAD, 32, 190 },
    },
    {
        { &sInputDisplayButtonMiniShoulderL, L_TRIG, 24, 195 },
        { &sInputDisplayButtonMiniShoulderR, R_TRIG, 51, 195 },
        { &sInputDisplayButtonMiniStart, START_BUTTON, 41, 202 },
        { &sInputDisplayButtonMiniB, B_BUTTON, 46, 208 },
        { &sInputDisplayButtonMiniA, A_BUTTON, 53, 213 },
        { &sInputDisplayButtonMiniZ, Z_TRIG, 40, 221 },
        { &sInputDisplayButtonMiniC0, U_CBUTTONS, 55, 199 },
        { &sInputDisplayButtonMiniD0, U_JPAD, 32, 209 },
        { &sInputDisplayButtonMiniC1, R_CBUTTONS, 59, 203 },
        { &sInputDisplayButtonMiniD1, R_JPAD, 32, 209 },
        { &sInputDisplayButtonMiniC2, D_CBUTTONS, 55, 207 },
        { &sInputDisplayButtonMiniD2, D_JPAD, 32, 209 },
        { &sInputDisplayButtonMiniC3, L_CBUTTONS, 51, 203 },
        { &sInputDisplayButtonMiniD3, L_JPAD, 32, 209 },
    },
};

struct InputDisplayControllerCache {
    // At most two page loads and 14 rectangles. The art list calls this list
    // once, surrounds it with housing and stick commands, and ends in RGBA mode.
    Gfx buttonsList[80];
    Gfx artList[40];
    s16 left, yOffset;
    u16 buttons;
    s8 mini, stickX, stickY;
    u8 buttonsReady, artReady;
};

// render_input_display runs once per frame. Match the graphics pool so a
// submitted art list and the button list it calls stay immutable in flight.
// exec_display_list writes back both lists before scheduling the task.
static struct InputDisplayControllerCache sControllerCaches[ARRAY_COUNT(gGfxPools)];

static s32 input_display_cache_list(Gfx *start, Gfx *list, s32 capacity) {
    s32 count = gDisplayListHead - start;
    if (count == 0 || count >= capacity) {
        return FALSE;
    }
    bcopy(start, list, count * sizeof(Gfx));
    gSPEndDisplayList(&list[count]);
    gDisplayListHead = start;
    gSPDisplayList(gDisplayListHead++, VIRTUAL_TO_PHYSICAL(list));
    return TRUE;
}

static void input_display_pressed_button(const struct InputDisplayButton *button, s32 yOffset,
                                         s32 *loadedPage) {
    const struct InputDisplayButtonSprite *sprite = button->sprite;
    const struct InputDisplaySprite *original = sprite->original;
    s32 x = button->x + sInputDisplayLeft;
    s32 y = button->y + yOffset - 2;
    if (x < 0 || y < 0) {
        input_display_texture(original, button->x, button->y + yOffset);
        *loadedPage = -1;
        return;
    }

    input_display_sprite_state(INPUT_TEXTURE_BUTTONS);
    if (*loadedPage != sprite->page) {
        gDPPipeSync(gDisplayListHead++);
        gDPLoadTextureBlock(gDisplayListHead++, sInputDisplayButtonPages[sprite->page].pixels,
                            G_IM_FMT_CI, G_IM_SIZ_8b, INPUT_DISPLAY_BUTTON_ATLAS_WIDTH,
                            sInputDisplayButtonPages[sprite->page].height, 0, G_TX_CLAMP, G_TX_CLAMP, 0,
                            0, 0, 0);
        *loadedPage = sprite->page;
    }
    gSPTextureRectangle(gDisplayListHead++, x << 2, y << 2, (x + original->width) << 2,
                        (y + original->height) << 2, G_TX_RENDERTILE, sprite->atlasX << 5,
                        sprite->atlasY << 5, 1024, 1024);
}

static void input_display_controller_art(s32 mini, u16 buttons, s32 yOffset) {
    const f32 stickScale = (mini ? 3.0f : 6.0f) / 64.0f;
    s32 stickX = (s32) roundf(sInputStickX * stickScale);
    s32 stickY = (s32) roundf(sInputStickY * stickScale);
    if (sInputStickMagnitude > 0.0f && stickX == 0 && stickY == 0) {
        if (absf(sInputStickX) >= absf(sInputStickY)) {
            stickX = sInputStickX > 0.0f ? 1 : -1;
        } else {
            stickY = sInputStickY > 0.0f ? 1 : -1;
        }
    }

    print_set_envcolour(255, 255, 255, 255);
    struct InputDisplayControllerCache *cache = &sControllerCaches[gGfxPool - gGfxPools];
    s32 sameButtons = cache->buttons == buttons && cache->left == sInputDisplayLeft
                      && cache->yOffset == yOffset && cache->mini == mini;
    if (cache->artReady && sameButtons && cache->stickX == stickX && cache->stickY == stickY) {
        gSPDisplayList(gDisplayListHead++, VIRTUAL_TO_PHYSICAL(cache->artList));
        sInputTextureMode = INPUT_TEXTURE_RGBA;
        sInputLoadedSprite = NULL;
        return;
    }

    Gfx *artStart = gDisplayListHead;
    if (mini) {
        input_display_controller_base(&sInputDisplayMiniBase, sInputDisplayMiniBaseCI8,
                                      INPUT_DISPLAY_MINI_BASE_CI8_STRIDE,
                                      INPUT_DISPLAY_MINI_BASE_CI8_STRIP_ROWS, 19, 194 + yOffset);
    } else {
        input_display_controller_base(&sInputDisplayBase, sInputDisplayBaseCI8,
                                      INPUT_DISPLAY_BASE_CI8_STRIDE, INPUT_DISPLAY_BASE_CI8_STRIP_ROWS,
                                      6, 160 + yOffset);
    }

    if (cache->buttonsReady && sameButtons) {
        gSPDisplayList(gDisplayListHead++, VIRTUAL_TO_PHYSICAL(cache->buttonsList));
        sInputTextureMode = INPUT_TEXTURE_BUTTONS;
        sInputLoadedSprite = NULL;
    } else {
        s32 loadedPage = -1;
        Gfx *buttonsStart = gDisplayListHead;
        for (s32 i = 0; i < ARRAY_COUNT(sInputDisplayButtons[mini]); i++) {
            const struct InputDisplayButton *button = &sInputDisplayButtons[mini][i];
            if (buttons & button->mask) {
                input_display_pressed_button(button, yOffset, &loadedPage);
            }
        }
        // The clipped path may finish with a different texture mode.
        cache->buttonsReady = sInputTextureMode == INPUT_TEXTURE_BUTTONS
                              && input_display_cache_list(buttonsStart, cache->buttonsList,
                                                          ARRAY_COUNT(cache->buttonsList));
    }
    if (mini) {
        input_display_texture(&sInputDisplayMiniStick, 27 + stickX, 202 - stickY + yOffset);
    } else {
        input_display_texture(&sInputDisplayStick, 21 + stickX, 176 - stickY + yOffset);
    }
    cache->artReady = input_display_cache_list(artStart, cache->artList, ARRAY_COUNT(cache->artList));
    cache->buttons = buttons;
    cache->left = sInputDisplayLeft;
    cache->yOffset = yOffset;
    cache->mini = mini;
    cache->stickX = stickX;
    cache->stickY = stickY;
}

static void input_display_format_integer(u32 value, char *text) {
    text[2] = '0' + value % 10;
    value /= 10;
    text[1] = '0' + value % 10;
    text[0] = '0' + value / 10;
}

static void input_display_format_hundredths(u32 value, char *text) {
    text[5] = '0' + value % 10;
    value /= 10;
    text[4] = '0' + value % 10;
    value /= 10;
    text[3] = '.';
    input_display_format_integer(value, text);
}

static void input_display_format_stick(struct StickReadout *stick, char label, u16 angle,
                                       u16 power100) {
    if (label) {
        stick->angle[0] = label;
    }
    input_display_format_hundredths(((u32) angle * 36000 + 32768) >> 16, stick->angle + (label != 0));
    input_display_format_hundredths(power100, stick->power);
    stick->power[6] = '%';
}

static void input_display_controller_numbers(const struct Controller *right, s32 center) {
    struct StickReadout sticks[2];
    s32 paired = right != NULL;
    sticks[0].y =
        SCREEN_HEIGHT - 10 - STICK_READOUT_HEIGHT - (game_options_get(GO_REMOVE_HUD_OVERSCAN) ? 0 : 12);
    input_display_format_stick(&sticks[0], paired ? 'L' : 0, sStickAngleBinary, sStickPowerPercent100);
    if (paired) {
        u16 angle = right->stickMag > 0.0f ? (u16) atan2s(right->stickX, right->stickY) : 0;
        u16 power100 = (u16) (right->stickMag * (10000.0f / 64.0f) + 0.5f);
        sticks[1].y = sticks[0].y + STICK_READOUT_HEIGHT;
        input_display_format_stick(&sticks[1], 'R', angle, power100);
    }

    input_display_reset_sprites();
    // Allow for the extra L/R glyph without crossing the left safe edge.
    print_outline_readouts(paired ? sInputDisplayLeft + 3 : center, sticks, paired);
    for (s32 i = 0; i < (paired ? 2 : 1); i++) {
        input_display_atlas_sprite(&sInputDisplayAtlasDegree, &sInputDisplayDegree,
                                   sticks[i].degreeX - sInputDisplayLeft, sticks[i].y + 3,
                                   INPUT_TEXTURE_DIGITS);
    }
    input_display_reset_sprites();
    // The former final text pass left this mode for later HUD commands.
    gDPSetRenderMode(gDisplayListHead++, G_RM_AA_ZB_OPA_SURF, G_RM_AA_ZB_OPA_SURF2);
}

static void input_display_controller(s32 mini, const struct Controller *right) {
    const struct InputHistoryEntry *entry = input_history_entry(&sInputHistory, 0);
    s32 edges = game_options_get(GO_REMOVE_HUD_OVERSCAN);
    s32 numbers = game_options_get(GO_CONTROLLER_NUMBERS);
    s32 yOffset = input_display_housing_offset(mini, edges, numbers);
    s32 savedLeft = sInputDisplayLeft;
    if (mini && edges) {
        // The small housing starts at x=19, the large one at x=6.
        sInputDisplayLeft -= 13;
    }
    input_display_controller_art(mini, entry->buttons, yOffset);
    s32 center = sInputDisplayLeft + (mini ? 19 + 25 : 6 + 50);
    sInputDisplayLeft = savedLeft;
    if (numbers) {
        input_display_controller_numbers(right, center);
    }
}

s32 input_display_render_commands(void) {
    if (gOptionsMenu.open || !input_display_enabled() || sInputHistory.length == 0) {
        return 0;
    }

    s32 controller = game_options_get(GO_CONTROLLER_DISPLAY);
    s32 numbers = controller && game_options_get(GO_CONTROLLER_NUMBERS);
    // Scissor, final texture state and colour restoration.
    s32 commands = 8;
    if (game_options_get(GO_INPUT_DISPLAY)) {
        // Each row can contain one ten-digit count or two three-digit counts, plus
        // glyphs, colours and its share of bracket commands. Include all texture setup.
        commands += 56 + 42 * input_display_history_row_limit(controller, numbers);
    }
    if (controller) {
        // Allow for building the housing, both button pages and stick before caching.
        commands += 160;
    }
    if (numbers) {
        // Two fourteen-glyph readouts, the degree sprites and texture setup.
        commands += 128;
    }
    return commands;
}

void render_input_display(void) {
    if (gOptionsMenu.open || !input_display_enabled() || sInputHistory.length == 0) {
        return;
    }
    // Draw after menus/fades, independently of their HUD masks or text colour state.
    sInputDisplayLeft = input_display_left();
    sInputTextureMode = INPUT_TEXTURE_UNSET;
    sInputLoadedSprite = NULL;
    bzero(gCurrEnvCol, sizeof(ColorRGBA));
    gDPSetScissor(gDisplayListHead++, G_SC_NON_INTERLACE, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    s32 controller = game_options_get(GO_CONTROLLER_DISPLAY);
    struct Controller right;
    s32 numbers = controller && game_options_get(GO_CONTROLLER_NUMBERS);
    s32 paired = numbers && game_options_input_camera_sample(&right);
    if (game_options_get(GO_INPUT_DISPLAY)) {
        sHistoryLabelCount = 0;
        sHistoryDigitRunCount = 0;
        sLastHold = 0;
        input_display_draw_history(numbers);
    }
    if (controller) {
        input_display_controller(controller == 2, paired ? &right : NULL);
    }
    input_display_reset_sprites();
    print_set_envcolour(255, 255, 255, 255);
    gDPPipeSync(gDisplayListHead++);
    gDPSetTexturePersp(gDisplayListHead++, G_TP_PERSP);
    gDPSetTextureFilter(gDisplayListHead++, G_TF_BILERP);
    gDPSetCombineMode(gDisplayListHead++, G_CC_SHADE, G_CC_SHADE);
}

#endif
