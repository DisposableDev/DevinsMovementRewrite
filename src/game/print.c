#include <ultra64.h>

#include "config.h"
#include "mario_character_text.h"
#include "game_init.h"
#include "memory.h"
#include "print.h"
#include "segment2.h"

extern const Gfx dl_color_digit_page0[];
extern const Gfx dl_color_digit_page1[];

/**
 * This file handles printing and formatting the colorful text that
 * appears when printing things such as "PRESS START".
 */

struct TextLabel {
    s32 x;
    s32 y;
    s16 length;
    u8 alpha;
    char buffer[51]; // 50 source characters plus a terminator, still one 64-byte allocation.
};

// The frame's graphics pool owns queued labels until render_text_labels consumes them.
static struct TextLabel *sTextLabels[52];
static s16 sTextLabelsCount;
static u8 sTextLabelAlpha = 255;

void print_text_set_alpha(u8 alpha) {
    sTextLabelAlpha = alpha;
}

// Formatted labels fill their buffer after allocation.
static struct TextLabel *queue_text(s32 x, s32 y, const char *str) {
    if (sTextLabelsCount >= (s32) ARRAY_COUNT(sTextLabels)
        || !gfx_pool_has_commands(gDisplayListHead,
                                  sizeof(struct TextLabel) / sizeof(Gfx) + MASTER_END_COMMANDS)) {
        return NULL;
    }
    struct TextLabel *label = alloc_display_list(sizeof(*label));
    if (label != NULL) {
        label->x = x;
        label->y = y;
        label->alpha = sTextLabelAlpha;
        if (str != NULL) {
            s32 length = 0;
            while (length < (s32) sizeof(label->buffer) - 1 && str[length] != 0) {
                label->buffer[length] = str[length];
                length++;
            }
            label->length = length;
        }
        sTextLabels[sTextLabelsCount++] = label;
    }
    return label;
}

// Return zero if the complete field won't fit. The HUD font uses M for minus
// and a nonprinting byte for padding. Zero padding precedes the sign.
static s32 write_integer(s32 n, u32 base, char *dest, s32 capacity, u8 width, s8 zeroPad) {
    if (base < 2 || base > 16 || width > capacity) {
        return 0;
    }

    // Unsigned subtraction also gives the magnitude of INT_MIN.
    u32 magnitude = n < 0 ? 0u - (u32) n : (u32) n;
    s32 length = 0;
    do {
        if (length >= capacity) {
            return 0;
        }
        u32 digit = magnitude % base;
        dest[length++] = digit < 10 ? '0' + digit : 'A' + digit - 10;
        magnitude /= base;
    } while (magnitude != 0);

    if (n < 0) {
        if (length >= capacity) {
            return 0;
        }
        dest[length++] = 'M';
    }
    while (length < width) {
        dest[length++] = zeroPad ? '0' : -1;
    }

    // The remainders were written least significant first.
    for (s32 i = 0; i < length / 2; i++) {
        char tmp = dest[i];
        dest[i] = dest[length - i - 1];
        dest[length - i - 1] = tmp;
    }
    return length;
}

void format_integer(s32 n, s32 base, char *dest, s32 *totalLength, u8 width, s8 zeroPad) {
    // A signed 32-bit value takes at most 33 characters in binary, including the sign.
    *totalLength += write_integer(n, base, dest, width > 33 ? width : 33, width, zeroPad);
}

void print_text_fmt_int(s32 x, s32 y, const char *str, s32 n) {
    struct TextLabel *label = queue_text(x, y, NULL);
    if (label == NULL) {
        return;
    }

    s32 length = 0;
    s32 capacity = sizeof(label->buffer) - 1;
    while (*str != 0 && length < capacity) {
        if (*str != '%') {
            label->buffer[length++] = *str++;
            continue;
        }

        str++;
        s32 width = 0;
        s32 zeroPad = *str == '0';
        while (*str >= '0' && *str <= '9' && width <= capacity) {
            width = width * 10 + (*str++ - '0');
        }
        if (width > capacity - length) {
            break;
        }
        s32 base;
        switch (*str++) {
            case 'b':
                base = 2;
                break;
            case 'o':
                base = 8;
                break;
            case 'd':
                base = 10;
                break;
            case 'x':
                base = 16;
                break;
            default:
                // Keep the valid prefix on an unsupported or incomplete format.
                label->length = length;
                return;
        }
        s32 written = write_integer(n, base, label->buffer + length, capacity - length, width, zeroPad);
        if (written == 0) {
            break;
        }
        length += written;
    }
    label->length = length;
}

void print_text(s32 x, s32 y, const char *str) {
    queue_text(x, y, str);
}

void print_text_centered(s32 x, s32 y, const char *str) {
    struct TextLabel *label = queue_text(x, y, str);
    if (label == NULL) {
        return;
    }
    label->buffer[label->length] = 0;
    const u8 *text = (const u8 *) label->buffer;
    enum MarioTextStyle style = mario_character_text_style();
    u8 namedText[mario_character_text_name_size(style, MARIO_TEXT_ASCII, text)];
    const u8 *displayText = mario_character_text_replace_name(style, MARIO_TEXT_ASCII, text, namedText);
    s32 visibleLength = 0;
    u8 previous = 0;
    for (s32 i = 0; displayText[i] != 0; i++) {
        if (mario_character_text_glyph(style, MARIO_TEXT_ASCII, &previous, displayText[i],
                                       displayText + i + 1)
            != MARIO_TEXT_SKIP) {
            visibleLength++;
        }
    }
    label->x -= visibleLength * 6; // Half the 12-pixel advance.
}

// The HUD atlas starts with ten digits followed by the uppercase alphabet.
s32 char_to_glyph_index(char c) {
    if (c >= 'A' && c <= 'Z') {
        return c - 'A' + 10;
    }
    if (c >= 'a' && c <= 'z') {
        return c - 'a' + 10;
    }
    if (c >= '0' && c <= '9') {
        return c - '0';
    }

    switch (c) {
        case '!':
            return GLYPH_EXCLAMATION_PNT;
        case '#':
            return GLYPH_TWO_EXCLAMATION;
        case '?':
            return GLYPH_QUESTION_MARK;
        case '&':
            return GLYPH_AMPERSAND;
        case '/':
            return GLYPH_PERCENT;
        case '-':
            return GLYPH_MINUS;
        case '*':
            return GLYPH_MULTIPLY;
        case '$':
            return GLYPH_COIN;
        case '@':
            return GLYPH_RED_COIN;
        case '+':
            return GLYPH_SILVER_COIN;
        case ',':
            return GLYPH_MARIO_HEAD;
        case '^':
            return GLYPH_STAR;
        case '.':
            return GLYPH_PERIOD;
        case '|':
            return GLYPH_BETA_KEY;
        default:
            return GLYPH_SPACE;
    }
}

/**
 * Adds an individual glyph to be rendered.
 */
void add_glyph_texture(s8 glyphIndex) {
    const Texture *const *glyphs = segmented_to_virtual(main_hud_lut);

    gDPPipeSync(gDisplayListHead++);
    gDPSetTextureImage(gDisplayListHead++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, glyphs[glyphIndex]);
    gSPDisplayList(gDisplayListHead++, dl_hud_img_load_tex_block);
}

#ifndef WIDESCREEN
/**
 * Clips textrect into the boundaries defined.
 */
void clip_to_bounds(s32 *x, s32 *y) {
    if (*x < TEXRECT_MIN_X) {
        *x = TEXRECT_MIN_X;
    }

    if (*x > TEXRECT_MAX_X) {
        *x = TEXRECT_MAX_X;
    }

    if (*y < TEXRECT_MIN_Y) {
        *y = TEXRECT_MIN_Y;
    }

    if (*y > TEXRECT_MAX_Y) {
        *y = TEXRECT_MAX_Y;
    }
}
#endif

/**
 * Renders the glyph that's set at the given position.
 */
static void render_textrect_t(s32 x, s32 y, s32 pos, s32 translucent, s32 t) {
    s32 rectX = x + pos * 12;
    s32 rectY = 224 - y;
    // COPY includes the lower/right edges; translucent one-cycle rendering excludes them.
    s32 rectExtent = translucent ? 16 : 15;

#ifndef WIDESCREEN
    // Widescreen permits glyphs outside the usual 320-pixel area.
    clip_to_bounds(&rectX, &rectY);
#endif
    gSPTextureRectangle(gDisplayListHead++, rectX * 4, rectY * 4, (rectX + rectExtent) * 4,
                        (rectY + rectExtent) * 4, G_TX_RENDERTILE, 0, t, (translucent ? 1 : 4) << 10,
                        1 << 10);
}

void render_textrect(s32 x, s32 y, s32 pos, s32 translucent) {
    render_textrect_t(x, y, pos, translucent, 0);
}

// Draw complete labels, keeping space for HUD state restoration and the frame terminator.
static void render_text_labels_internal(s32 white) {
    s32 i;
    s32 j;
    s8 glyphIndex;
    u8 currentAlpha = 255;
    s32 usedTranslucency = FALSE;
    s32 digitPage = -1;
    Mtx *mtx;

    if (sTextLabelsCount == 0) {
        return;
    }

    // Projection and HUD setup take three commands, teardown takes at most two.
    if (!gfx_pool_has_commands(gDisplayListHead,
                               sizeof(*mtx) / sizeof(Gfx) + 3 + 2 + MASTER_END_COMMANDS)) {
        sTextLabelsCount = 0;
        return;
    }
    mtx = alloc_display_list(sizeof(*mtx));
    if (mtx == NULL) {
        sTextLabelsCount = 0;
        return;
    }

    guOrtho(mtx, 0.0f, SCREEN_WIDTH, 0.0f, SCREEN_HEIGHT, -10.0f, 10.0f, 1.0f);
    gSPPerspNormalize(gDisplayListHead++, 0xFFFF);
    gSPMatrix(gDisplayListHead++, VIRTUAL_TO_PHYSICAL(mtx),
              G_MTX_PROJECTION | G_MTX_LOAD | G_MTX_NOPUSH);
    gSPDisplayList(gDisplayListHead++, dl_hud_img_begin);

    enum MarioTextStyle style = mario_character_text_style();
    for (i = 0; i < sTextLabelsCount; i++) {
        struct TextLabel *label = sTextLabels[i];
        label->buffer[label->length] = 0;
        const u8 *text = (const u8 *) label->buffer;
        u8 namedText[mario_character_text_name_size(style, MARIO_TEXT_ASCII, text)];
        const u8 *displayText =
            mario_character_text_replace_name(style, MARIO_TEXT_ASCII, text, namedText);
        // Each unpaged glyph loads a texture and draws a rectangle (three commands each).
        s32 glyphs = displayText == text ? label->length : (s32) sizeof(namedText) - 1;
#ifdef VERSION_EU
        glyphs *= 2; // The umlaut can add a second glyph.
#endif
        s32 translucent = white || label->alpha != 255;
        s32 setup = translucent ? 6 : (currentAlpha != 255);
        if (!gfx_pool_has_commands(gDisplayListHead, setup + 6 * glyphs + 2 + MASTER_END_COMMANDS)) {
            break;
        }
        if (translucent) {
            usedTranslucency = TRUE;
            gDPPipeSync(gDisplayListHead++);
            gDPSetCycleType(gDisplayListHead++, G_CYC_1CYCLE);
            gDPSetAlphaCompare(gDisplayListHead++, G_AC_NONE);
            if (white) {
                // Preserve glyph coverage while replacing the colored texture with white.
                gDPSetCombineLERP(gDisplayListHead++, 0, 0, 0, ENVIRONMENT, TEXEL0, 0, ENVIRONMENT, 0,
                                  0, 0, 0, ENVIRONMENT, TEXEL0, 0, ENVIRONMENT, 0);
            } else {
                gDPSetCombineMode(gDisplayListHead++, G_CC_FADEA, G_CC_FADEA);
            }
            gDPSetRenderMode(gDisplayListHead++, G_RM_AA_XLU_SURF, G_RM_AA_XLU_SURF2);
            gDPSetEnvColor(gDisplayListHead++, 255, 255, 255, label->alpha);
        } else if (currentAlpha != 255) {
            gSPDisplayList(gDisplayListHead++, dl_hud_img_begin);
        }
        currentAlpha = label->alpha;
        u8 previous = 0;
        s32 glyphPos = 0;
        for (j = 0; displayText[j] != 0; j++) {
            u8 glyph = mario_character_text_glyph(style, MARIO_TEXT_ASCII, &previous, displayText[j],
                                                  displayText + j + 1);
            if (glyph == MARIO_TEXT_SKIP) {
                continue;
            }
            glyphIndex = char_to_glyph_index(glyph);

            if (glyphIndex >= 0 && glyphIndex < 10) {
                s32 page = glyphIndex >= 5;
                if (digitPage != page) {
                    gDPPipeSync(gDisplayListHead++);
                    gSPDisplayList(gDisplayListHead++,
                                   page ? dl_color_digit_page1 : dl_color_digit_page0);
                    digitPage = page;
                }
                render_textrect_t(label->x, label->y, glyphPos, translucent,
                                  (glyphIndex - page * 5) * 16 * 32);
                glyphPos++;
                continue;
            }
            if (glyphIndex != GLYPH_SPACE) {
                digitPage = -1;
#ifdef VERSION_EU
                // Beta Key was removed by EU, so glyph slot reused.
                // This produces a colorful Ü.
                if (glyphIndex == GLYPH_BETA_KEY) {
                    add_glyph_texture(GLYPH_U);
                    render_textrect(label->x, label->y, glyphPos, translucent);

                    add_glyph_texture(GLYPH_UMLAUT);
                    render_textrect(label->x, label->y + 3, glyphPos, translucent);
                } else {
                    add_glyph_texture(glyphIndex);
                    render_textrect(label->x, label->y, glyphPos, translucent);
                }
#else
                add_glyph_texture(glyphIndex);
                render_textrect(label->x, label->y, glyphPos, translucent);
#endif
            }
            glyphPos++;
        }
    }

    gSPDisplayList(gDisplayListHead++, dl_hud_img_end);
    if (usedTranslucency) {
        gDPSetEnvColor(gDisplayListHead++, 255, 255, 255, 255);
    }

    sTextLabelsCount = 0;
}

void render_text_labels(void) {
    render_text_labels_internal(FALSE);
}

void render_text_labels_white(void) {
    render_text_labels_internal(TRUE);
}
