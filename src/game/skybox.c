#include <PR/ultratypes.h>

#include "area.h"
#include "engine/math_util.h"
#include "geo_misc.h"
#include "gfx_dimensions.h"
#include "level_update.h"
#include "memory.h"
#include "save_file.h"
#include "segment2.h"
#include "sm64.h"
#include "geo_commands.h"
#include "color_presets.h"

/**
 * @file skybox.c
 *
 * Implements the skybox background.
 *
 * It's not exactly a sky"box": it's more of a sky tilemap. It renders a 3x3 grid of 32x32 pieces of the
 * whole skybox image, starting from the top left based on the camera's rotation. A skybox image has 64
 * unique 32x32 tiles, with the first two columns duplicated for a total of 80.
 *
 * The tiles are mapped to world space such that 2 full tiles fit on the screen, for a total of
 * 8 tiles around the full 360 degrees. Each tile takes up 45 degrees of the camera's field of view, and
 * the code draws 3 tiles or 135 degrees of the skybox in a frame. But only 2 tiles, or 90 degrees, can
 * fit on-screen at a time.
 *
 * @bug FOV is handled strangely by the code. It is used to scale and rotate the skybox, when really it
 * should probably only be used to calculate the distance drawn from the center of the looked-at tile.
 * But since the game always sets it to 90 degrees, the skybox always scales and rotates the same,
 * regardless of the camera's actual FOV. So even if the camera's FOV is 10 degrees the game draws a
 * full 90 degrees of the skybox, which makes the sky look really far away.
 *
 * @bug Skyboxes unnecessarily repeat the first 2 columns when they could just wrap the col index.
 * Although, the wasted space is only about 128 bytes for each image.
 */

/**
 * Describes the position, tiles, and orientation of the skybox image.
 *
 * Describes the scaled x and y offset into the tilemap, based on the yaw and pitch.  Computes the
 * upperLeftTile index into the skybox's tile list using scaledX and scaledY. See get_top_left_tile_idx.
 *
 * The skybox is always drawn behind everything, because in the level's geo script, the skybox is drawn
 * first, in a display list with the Z buffer disabled
 */
struct Skybox {
    /// The camera's yaw, from 0 to 65536, which maps to 0 to 360 degrees
    u16 yaw;
    /// The camera's pitch, which is bounded by +-16384, which maps to -90 to 90 degrees
    s16 pitch;
    /// The skybox's X position in world space
    s32 scaledX;
    /// The skybox's Y position in world space
    s32 scaledY;

    /// The index of the upper-left tile in the 3x3 grid that gets drawn
    s32 upperLeftTile;
};

struct Skybox sSkyBoxInfo[2];

typedef const Gfx *const SkyboxMaterial[80 * SKYBOX_SIZE * SKYBOX_SIZE];

extern SkyboxMaterial bbh_skybox_ptrlist;
extern SkyboxMaterial bidw_skybox_ptrlist;
extern SkyboxMaterial bitfs_skybox_ptrlist;
extern SkyboxMaterial bits_skybox_ptrlist;
extern SkyboxMaterial ccm_skybox_ptrlist;
extern SkyboxMaterial cloud_floor_skybox_ptrlist;
extern SkyboxMaterial clouds_skybox_ptrlist;
extern SkyboxMaterial ssl_skybox_ptrlist;
extern SkyboxMaterial water_skybox_ptrlist;
extern SkyboxMaterial wdw_skybox_ptrlist;

SkyboxMaterial *sSkyboxTextures[10] = {
    &water_skybox_ptrlist,  &bitfs_skybox_ptrlist, &wdw_skybox_ptrlist, &cloud_floor_skybox_ptrlist,
    &ccm_skybox_ptrlist,    &ssl_skybox_ptrlist,   &bbh_skybox_ptrlist, &bidw_skybox_ptrlist,
    &clouds_skybox_ptrlist, &bits_skybox_ptrlist,
};

/**
 * The skybox color mask.
 * The final color of each pixel is computed from the bitwise AND of the color and the texture.
 */
ColorRGB sSkyboxColors[] = {
    COLOR_RGB_JRB_SKY,
    COLOR_RGB_WHITE,
};

/**
 * Constant used to scale the skybox horizontally to a multiple of the screen's width
 */
#define SKYBOX_WIDTH (4 * SCREEN_WIDTH)
/**
 * Constant used to scale the skybox vertically to a multiple of the screen's height
 */
#define SKYBOX_HEIGHT (4 * SCREEN_HEIGHT)

/**
 * The tile's width in world space.
 * By default, two full tiles can fit in the screen.
 */
#define SKYBOX_TILE_WIDTH (SCREEN_WIDTH / (2 * SKYBOX_SIZE))
/**
 * The tile's height in world space.
 * By default, two full tiles can fit in the screen.
 */
#define SKYBOX_TILE_HEIGHT (SCREEN_HEIGHT / (2 * SKYBOX_SIZE))

/**
 * The horizontal length of the skybox tilemap in tiles.
 */
#define SKYBOX_COLS (10 * SKYBOX_SIZE)
/**
 * The vertical length of the skybox tilemap in tiles.
 */
#define SKYBOX_ROWS (8 * SKYBOX_SIZE)

#if SKYBOX_SIZE == 1
// The white tiles share the same vertices across all backgrounds and camera positions.
#define SKY_CORNER(col, row, s, t)                                                                     \
    {                                                                                                  \
        {                                                                                              \
            { (col) * SKYBOX_TILE_WIDTH, SKYBOX_HEIGHT - (row) * SKYBOX_TILE_HEIGHT, -1 }, 0,          \
                { (s) << 5, (t) << 5 }, {                                                              \
                255, 255, 255, 255                                                                     \
            }                                                                                          \
        }                                                                                              \
    }
#define SKY_TILE(x, y)                                                                                 \
    {                                                                                                  \
        SKY_CORNER(x, y, 0, 0), SKY_CORNER(x, y + 1, 0, 31), SKY_CORNER(x + 1, y + 1, 31, 31),         \
            SKY_CORNER(x + 1, y, 31, 0)                                                                \
    }
#define SKY_ROW(y)                                                                                     \
    SKY_TILE(0, y), SKY_TILE(1, y), SKY_TILE(2, y), SKY_TILE(3, y), SKY_TILE(4, y), SKY_TILE(5, y),    \
        SKY_TILE(6, y), SKY_TILE(7, y), SKY_TILE(8, y), SKY_TILE(9, y)
static const Vtx sWhiteSkyTiles[SKYBOX_ROWS * SKYBOX_COLS][4] = {
    SKY_ROW(0), SKY_ROW(1), SKY_ROW(2), SKY_ROW(3), SKY_ROW(4), SKY_ROW(5), SKY_ROW(6), SKY_ROW(7),
};
#undef SKY_ROW
#undef SKY_TILE
#undef SKY_CORNER
#endif

/**
 * Convert the camera's yaw into an x position into the scaled skybox image.
 *
 * fov is always 90 degrees, set in draw_skybox_facing_camera.
 *
 * The calculation performed is equivalent to (360 / fov) * (yaw / 65536) * SCREEN_WIDTH
 * in other words: (the number of fov-sized parts of the circle there are) *
 *                 (how far is the camera rotated from 0, scaled 0 to 1)   *
 *                 (the screen width)
 */
s32 calculate_skybox_scaled_x(s8 player, f32 fov) {
    f32 yaw = sSkyBoxInfo[player].yaw;

    f32 yawScaled = SCREEN_WIDTH * 360.0f * yaw / (fov * 65536.0f);
    // Round the scaled yaw. Since yaw is a u16, it doesn't need to check for < 0
    s32 scaledX = yawScaled + 0.5f;

    if (scaledX > SKYBOX_WIDTH) {
        scaledX -= scaledX / SKYBOX_WIDTH * SKYBOX_WIDTH;
    }
    return SKYBOX_WIDTH - scaledX;
}

/**
 * Convert the camera's pitch into a y position in the scaled skybox image.
 *
 * fov may have been used in an earlier version, but the developers changed the function to always use
 * 90 degrees.
 */
s32 calculate_skybox_scaled_y(s8 player, UNUSED f32 fov) {
    // Convert pitch to degrees. Pitch is bounded between -90 (looking down) and 90 (looking up).
    f32 pitchInDegrees = (f32) sSkyBoxInfo[player].pitch * 360.0f / 65535.0f;

    // Scale by 360 / fov
    f32 degreesToScale = 360.0f * pitchInDegrees / 90.0f;
    s32 roundedY = roundf(degreesToScale);

    // Since pitch can be negative, and the tile grid starts 1 octant above the camera's focus, add
    // 5 octants to the y position
    s32 scaledY = roundedY + (5 * SKYBOX_SIZE) * SKYBOX_TILE_HEIGHT;

    return CLAMP(scaledY, SCREEN_HEIGHT, SKYBOX_HEIGHT);
}

/**
 * Converts the upper left xPos and yPos to the index of the upper left tile in the skybox.
 */
static s32 get_top_left_tile_idx(s8 player) {
    s32 tileCol = sSkyBoxInfo[player].scaledX / SKYBOX_TILE_WIDTH;
    s32 tileRow = (SKYBOX_HEIGHT - sSkyBoxInfo[player].scaledY) / SKYBOX_TILE_HEIGHT;

    return tileRow * SKYBOX_COLS + tileCol;
}

/**
 * Generates vertices for the skybox tile.
 *
 * @param tileIndex The index into the 32x32 sections of the whole skybox image. The index is converted
 *                  into an x and y by modulus and division by SKYBOX_COLS. x and y are then scaled by
 *                  SKYBOX_TILE_WIDTH to get a point in world space.
 */
Vtx *make_skybox_rect(s32 tileIndex, s8 colorIndex) {
    Vtx *verts = alloc_display_list(4 * sizeof(*verts));
    s16 x = tileIndex % SKYBOX_COLS * SKYBOX_TILE_WIDTH;
    s16 y = SKYBOX_HEIGHT - tileIndex / SKYBOX_COLS * SKYBOX_TILE_HEIGHT;

    if (verts != NULL) {
        make_vertex(verts, 0, x, y, -1, 0, 0, sSkyboxColors[colorIndex][0],
                    sSkyboxColors[colorIndex][1], sSkyboxColors[colorIndex][2], 255);
        make_vertex(verts, 1, x, y - SKYBOX_TILE_HEIGHT, -1, 0, 31 << 5, sSkyboxColors[colorIndex][0],
                    sSkyboxColors[colorIndex][1], sSkyboxColors[colorIndex][2], 255);
        make_vertex(verts, 2, x + SKYBOX_TILE_WIDTH, y - SKYBOX_TILE_HEIGHT, -1, 31 << 5, 31 << 5,
                    sSkyboxColors[colorIndex][0], sSkyboxColors[colorIndex][1],
                    sSkyboxColors[colorIndex][2], 255);
        make_vertex(verts, 3, x + SKYBOX_TILE_WIDTH, y, -1, 31 << 5, 0, sSkyboxColors[colorIndex][0],
                    sSkyboxColors[colorIndex][1], sSkyboxColors[colorIndex][2], 255);
    }
    return verts;
}

/**
 * Draws a 3x3 grid of 32x32 sections of the original skybox image.
 * The row and column are converted into an index into the skybox's tile list, which is then drawn in
 * world space so that the tiles will rotate with the camera.
 */
void draw_skybox_tile_grid(Gfx **dlist, s8 background, s8 player, s8 colorIndex) {
    s32 row;
    s32 col;

    for (row = 0; row < (3 * SKYBOX_SIZE); row++) {
        for (col = 0; col < (3 * SKYBOX_SIZE); col++) {
            s32 tileIndex = sSkyBoxInfo[player].upperLeftTile + row * SKYBOX_COLS + col;
            if (tileIndex >= SKYBOX_ROWS * SKYBOX_COLS) {
                continue;
            }

            const Gfx *const material =
                (*(SkyboxMaterial *) segmented_to_virtual(sSkyboxTextures[background]))[tileIndex];
            const Vtx *vertices;
#if SKYBOX_SIZE == 1
            if (colorIndex == 1) {
                vertices = sWhiteSkyTiles[tileIndex];
            } else
#endif
            {
                vertices = make_skybox_rect(tileIndex, colorIndex);
                if (vertices == NULL) {
                    continue;
                }
            }

            gSPDisplayList((*dlist)++, material);
            gSPVertex((*dlist)++, VIRTUAL_TO_PHYSICAL(vertices), 4, 0);
            gSPDisplayList((*dlist)++, dl_draw_quad_verts_0123);
        }
    }
}

static void create_skybox_ortho_matrix(s8 player, Mtx *mtx) {
    f32 left = sSkyBoxInfo[player].scaledX;
    f32 right = sSkyBoxInfo[player].scaledX + SCREEN_WIDTH;
    f32 bottom = sSkyBoxInfo[player].scaledY - SCREEN_HEIGHT;
    f32 top = sSkyBoxInfo[player].scaledY;

#ifdef WIDESCREEN
    f32 half_width = (4.0f / 3.0f) / GFX_DIMENSIONS_ASPECT_RATIO * SCREEN_CENTER_X;
    f32 center = (sSkyBoxInfo[player].scaledX + SCREEN_CENTER_X);
    if (half_width < SCREEN_CENTER_X) {
        // A wider screen than 4:3
        left = center - half_width;
        right = center + half_width;
    }
#endif

    static struct SkyProjection {
        f32 left, right, bottom, top;
        Mtx matrix;
    } cache[ARRAY_COUNT(sSkyBoxInfo)];
    struct SkyProjection *entry = &cache[player];
    if (entry->left != left || entry->right != right || entry->bottom != bottom || entry->top != top) {
        guOrtho(&entry->matrix, left, right, bottom, top, 0.0f, 3.0f, 1.0f);
        entry->left = left;
        entry->right = right;
        entry->bottom = bottom;
        entry->top = top;
    }
    // Submitted display lists must remain valid when the next view changes the cache.
    *mtx = entry->matrix;
}

/**
 * Creates the skybox's display list, then draws the 3x3 grid of tiles.
 */
Gfx *init_skybox_display_list(s8 player, s8 background, s8 colorIndex) {
    // Each tile calls its material, sets its vertices, and draws its quad.
    s32 dlCommandCount = 5 + 9 * sqr(SKYBOX_SIZE) * 3;
    // Reserve the matrix and list together so a failed skybox leaves the pool intact.
    Gfx *skybox = alloc_display_list(dlCommandCount * sizeof(Gfx) + sizeof(Mtx));
    if (skybox == NULL) {
        return NULL;
    }
    Gfx *dlist = skybox;
    Mtx *ortho = (Mtx *) (skybox + dlCommandCount);
    create_skybox_ortho_matrix(player, ortho);

    gSPDisplayList(dlist++, dl_skybox_begin);
    gSPMatrix(dlist++, VIRTUAL_TO_PHYSICAL(ortho), G_MTX_PROJECTION | G_MTX_MUL | G_MTX_NOPUSH);
    gSPDisplayList(dlist++, dl_skybox_tile_tex_settings);
    draw_skybox_tile_grid(&dlist, background, player, colorIndex);
    gSPDisplayList(dlist++, dl_skybox_end);
    gSPEndDisplayList(dlist);
    return skybox;
}

/**
 * Draw a skybox facing the direction from pos to foc.
 *
 * @param player Unused, determines which orientation info struct to update
 * @param background The skybox image to use
 * @param fov Unused. It SHOULD control how much the skybox is scaled, but the way it's coded it just
 *            controls how fast the skybox rotates. The given value is replaced with 90 right before the
 *            dl is created
 * @param posX,posY,posZ The camera's position
 * @param focX,focY,focZ The camera's focus.
 */
Gfx *create_skybox_facing_camera(s8 player, s8 background, f32 fov, Vec3f pos, Vec3f focus) {
    s8 colorIndex = 1;

#ifdef ENABLE_VANILLA_LEVEL_SPECIFIC_CHECKS
    // For the "Plunder in the Sunken Ship" star in JRB, make the sky darker and slightly green.
    if (background == BACKGROUND_ABOVE_CLOUDS && gCurrActNum == 1) {
        colorIndex = 0;
    }
#endif

    //! fov is always set to 90.0f. If this line is removed, then the game crashes because fov is 0 on
    //! the first frame, which causes a floating point divide by 0
    fov = 90.0f;
    s16 yaw;
    f32 dist;
    vec3f_get_dist_and_angle(pos, focus, &dist, &sSkyBoxInfo[player].pitch, &yaw);
    sSkyBoxInfo[player].yaw = yaw;
    sSkyBoxInfo[player].scaledX = calculate_skybox_scaled_x(player, fov);
    sSkyBoxInfo[player].scaledY = calculate_skybox_scaled_y(player, fov);
    sSkyBoxInfo[player].upperLeftTile = get_top_left_tile_idx(player);

    return init_skybox_display_list(player, background, colorIndex);
}
