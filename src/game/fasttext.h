#ifndef FASTTEXT_H
#define FASTTEXT_H

#include <PR/gbi.h>

void drawSmallString_impl(Gfx **, int, int, const char *, int, int, int);
// Append supported ASCII glyphs with the fast font and combiner already selected.
Gfx *drawSmallStringGlyphs(Gfx *, int, int, const char *);

static inline void drawSmallString(Gfx **dl, int x, int y, const char *string) {
    drawSmallString_impl(dl, x, y, string, 255, 255, 255);
}

static inline void drawSmallStringCol(Gfx **dl, int x, int y, const char *string, int r, int g, int b) {
    drawSmallString_impl(dl, x, y, string, r, g, b);
}

#endif
