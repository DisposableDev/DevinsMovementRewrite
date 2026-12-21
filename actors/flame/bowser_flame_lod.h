#ifndef BOWSER_FLAME_LOD_H
#define BOWSER_FLAME_LOD_H

#define BOWSER_FLAME_FRAME_COUNT 8

enum BowserFlameLod {
    BOWSER_FLAME_CROPPED,
    BOWSER_FLAME_ATLAS,
    BOWSER_FLAME_LOD_COUNT,
};

struct BowserFlameMaterial {
    const Gfx *full;
    const Gfx *draw;
    const Gfx *load;
};

extern const struct BowserFlameMaterial gBowserFlameMaterials[BOWSER_FLAME_LOD_COUNT][2]
                                                             [BOWSER_FLAME_FRAME_COUNT];

#endif
