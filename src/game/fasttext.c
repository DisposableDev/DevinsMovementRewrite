// This file is a modification of a file from https://github.com/danbolt/n64-jam-1, which was licensed
// under the MPL-2.0 License See the original repo for more details.

#include <ultra64.h>
#include "fasttext.h"
#include "macros.h"

#define FAST_TEXT_FIRST_CHAR ' '
#define FAST_TEXT_LAST_CHAR '~'
#define TAB_WIDTH 16

#define G_CC_TEXT PRIMITIVE, 0, TEXEL0, 0, 0, 0, 0, TEXEL0

ALIGNED8 static const u8 fast_font[] = {
#include "textures/fasttext/newfont2.ia4.preswap.inc.c"
};

// Map ASCII through the omitted ranges in the glyph sheet.
static int fast_text_glyph_x(u8 letter) {
    int idx = letter;
    if (letter > 'z') {
        idx -= (3 + 2 + 3 + 1 + 3);
    } else if (letter > '^') {
        idx -= (2 + 3 + 1 + 3);
    } else if (letter > 'Z') {
        idx -= (3 + 1 + 3);
    } else if (letter > '?') {
        idx -= (1 + 3);
    } else if (letter > ';') {
        idx -= (3);
    }

    return (idx - '!') * 8;
}

static const u8 fast_text_font_kerning[] = {
    /* */ 2, /*!*/ 4, /*"*/ 5, /*#*/ 0, /*$*/ 0, /*%*/ 7, /*&*/ 7, /*'*/ 2,
    /*(*/ 5, /*)*/ 5, /***/ 0, /*+*/ 7, /*,*/ 3, /*-*/ 7, /*.*/ 3, /*/*/ 7,
    /*0*/ 7, /*1*/ 7, /*2*/ 7, /*3*/ 7, /*4*/ 7, /*5*/ 7, /*6*/ 7, /*7*/ 7,
    /*8*/ 7, /*9*/ 7, /*:*/ 3, /*;*/ 3, /*<*/ 0, /*=*/0,  /*>*/ 0, /*?*/ 7,
    /*@*/ 0, /*A*/ 7, /*B*/ 7, /*C*/ 7, /*D*/ 7, /*E*/ 7, /*F*/ 7, /*G*/ 7,
    /*H*/ 7, /*I*/ 6, /*J*/ 7, /*K*/ 7, /*L*/ 7, /*M*/ 7, /*N*/ 7, /*O*/ 7,
    /*P*/ 7, /*Q*/ 7, /*R*/ 7, /*S*/ 7, /*T*/ 7, /*U*/ 7, /*V*/ 7, /*W*/ 7,
    /*X*/ 7, /*Y*/ 7, /*Z*/ 7, /*[*/ 0, /*\*/ 0, /*]*/ 0, /*^*/ 6, /*_*/ 0,
    /*`*/ 0, /*a*/ 6, /*b*/ 6, /*c*/ 6, /*d*/ 6, /*e*/ 6, /*f*/ 6, /*g*/ 6,
    /*h*/ 6, /*i*/ 2, /*j*/ 6, /*k*/ 5, /*l*/ 3, /*m*/ 6, /*n*/ 6, /*o*/ 6,
    /*p*/ 6, /*q*/ 6, /*r*/ 6, /*s*/ 6, /*t*/ 6, /*u*/ 6, /*v*/ 6, /*w*/ 6,
    /*x*/ 6, /*y*/ 6, /*z*/ 6, /*{*/ 0, /*|*/ 0, /*}*/ 0, /*~*/ 7,
};

Gfx *drawSmallStringGlyphs(Gfx *dlHead, int x, int y, const char *string) {
    int xPos = x;
    int yPos = y;
    for (; *string != '\0'; string++) {
        u8 glyph = *string;
        if (glyph == '\n') {
            xPos = x;
            yPos += 12;
            continue;
        }

        if (glyph == '\t') {
            int xDist = xPos - x + 1;
            int tabCount = (xDist + TAB_WIDTH - 1) / TAB_WIDTH;
            xPos = tabCount * TAB_WIDTH + x;
            continue;
        }

        if (glyph < FAST_TEXT_FIRST_CHAR || glyph > FAST_TEXT_LAST_CHAR) {
            continue;
        }
        u8 advance = fast_text_font_kerning[glyph - FAST_TEXT_FIRST_CHAR];
        if (glyph != ' ' && advance != 0) {
            // Lowercase j samples one texture-coordinate unit to the right.
            int s = (fast_text_glyph_x(glyph) << 5) + (glyph == 'j');
            gSPTextureRectangle(dlHead++, xPos * 4, yPos * 4, (xPos + 8) * 4, (yPos + 12) * 4, 0, s, 0,
                                1 << 10, 1 << 10);
        }
        xPos += advance;
    }
    return dlHead;
}

void drawSmallString_impl(Gfx **dl, int x, int y, const char *string, int r, int g, int b) {
    Gfx *dlHead = *dl;

    gDPLoadTextureBlock_4bS(dlHead++, fast_font, G_IM_FMT_IA, 672, 12, 0, G_TX_MIRROR | G_TX_WRAP,
                            G_TX_MIRROR | G_TX_WRAP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
    gDPSetPrimColor(dlHead++, 0, 0, r, g, b, 255);
    gDPSetCombineMode(dlHead++, G_CC_TEXT, G_CC_TEXT);
    gDPPipeSync(dlHead++);

    dlHead = drawSmallStringGlyphs(dlHead, x, y, string);

    gDPSetPrimColor(dlHead++, 0, 0, 255, 255, 255, 255);
    gDPPipeSync(dlHead++);

    *dl = dlHead;
}
