#ifndef CASTLE_INSIDE_AREA_BANK_H
#define CASTLE_INSIDE_AREA_BANK_H

#include <PR/ultratypes.h>
#include "segment_names.h"

#define CASTLE_AREA_BANK_MAGIC 0x43415354
#define CASTLE_AREA_BANK_LOAD_COURSE_TEXTURES (1 << 0)
#define CASTLE_AREA_BANK_HAS_TERRAIN (1 << 1)
#define CASTLE_AREA_BANK_HEADER_ATTR __attribute__((section(".castle_area_bank_header"), used))

/* This header is linked at the start of each Castle area data segment. */
struct CastleAreaBankHeader {
    u32 magic;
    u32 flags;
    void *terrainData;
    void *surfaceRooms;
};

#endif
