/* skybox generator */

#define _GNU_SOURCE
#include <assert.h>
#include <string.h>
#include <stdint.h>
#include <stdlib.h>
#include <limits.h>
#include <stdio.h>
#include <stdbool.h>
#include <math.h>

#include "n64graphics.h"
#include "utils.h"
#include "config.h"

#define SKYCONV_ENCODING ENCODING_U8

typedef struct {
    rgba *px;
    bool useless;
    unsigned int pos;
} TextureTile;

typedef enum { InvalidType = -1, Skybox, Cake, CakeEU, ImageType_MAX } ImageType;

typedef enum { InvalidMode = -1, Combine, Split } OperationMode;

typedef struct {
    int imageWidth, imageHeight;
    int tileWidth, tileHeight;
    int numCols, numRows;
    bool wrapX;
    bool optimizePositions;
} ImageProps;

static const ImageProps IMAGE_PROPERTIES[ImageType_MAX][2] = {
    [Skybox] = {
        {(248 * SKYBOX_SIZE), (248 * SKYBOX_SIZE), 31, 31, (8 * SKYBOX_SIZE), (8 * SKYBOX_SIZE), true, true},
        {(256 * SKYBOX_SIZE), (256 * SKYBOX_SIZE), 32, 32, (8 * SKYBOX_SIZE), (8 * SKYBOX_SIZE), true, true},
    },
    [Cake] = {
        {316, 228, 63, 29, 5, 8, false, false},
        {320, 240, 64, 30, 5, 8, false, false},
    },
    [CakeEU] = {
        {320, 224, 64, 32, 5, 7, false, false},
        {320, 224, 64, 32, 5, 7, false, false},
    },
};

typedef struct {
    int cols, rows;
} TableDimension;

static const TableDimension TABLE_DIMENSIONS[ImageType_MAX] = {
    [Skybox] = { (8 * SKYBOX_SIZE), (10 * SKYBOX_SIZE) },
    [Cake] = { 5, 8 },
    [CakeEU] = { 5, 7 },
};

TextureTile *tiles;
ImageType type = InvalidType;
OperationMode mode = InvalidMode;
char *programName;
char *input, *output;
char *writeDir;
char skyboxName[256];
bool expanded = false;
bool writeTiles;

static void allocate_tiles() {
    const ImageProps props = IMAGE_PROPERTIES[type][true];
    int tileWidth = props.tileWidth;
    int tileHeight = props.tileHeight;
    int numRows = props.numRows;
    int numCols = props.numCols;

    size_t texelsPerTile = tileWidth * tileHeight;
    size_t numTiles = numRows * numCols;
    tiles = calloc(numTiles, sizeof(*tiles));
    rgba *tileData = calloc(numTiles * texelsPerTile, sizeof(*tileData));
    if (tiles == NULL || tileData == NULL) {
        free(tiles);
        free(tileData);
        fputs("Failed to allocate image tiles.\n", stderr);
        exit(EXIT_FAILURE);
    }
    for (int row = 0; row < numRows; ++row) {
        for (int col = 0; col < numCols; ++col) {
            tiles[row * numCols + col].px = tileData + (row * numCols + col) * texelsPerTile;
        }
    }
}

static void free_tiles() {
    free(tiles->px);
    free(tiles);
}

static void split_tile(int col, int row, rgba *image, bool expanded) {
    const ImageProps props = IMAGE_PROPERTIES[type][expanded];
    int tileWidth = props.tileWidth;
    int tileHeight = props.tileHeight;
    int imageWidth = props.imageWidth;
    int imageHeight = props.imageHeight;
    int numCols = props.numCols;

    int expandedWidth = IMAGE_PROPERTIES[type][true].tileWidth;

    rgba black = { 0, 0, 0, 0 };

    for (int y = 0; y < tileHeight; y++) {
        for (int x = 0; x < tileWidth; x++) {
            int ny = row * tileHeight + y;
            int nx = col * tileWidth + x;
            if (type == CakeEU) {
                tiles[row * numCols + col].px[y * expandedWidth + x] = image[(ny * imageWidth + nx)];
            } else {
                if (nx < imageWidth && ny < imageHeight) {
                    tiles[row * numCols + col].px[y * expandedWidth + x] =
                        image[(ny * imageWidth + nx)];
                } else {
                    tiles[row * numCols + col].px[y * expandedWidth + x] = black;
                }
            }
        }
    }
}

static void expand_tiles(ImageType imageType) {
    const ImageProps props = IMAGE_PROPERTIES[imageType][true];
    int numRows = props.numRows;
    int numCols = props.numCols;
    int tileWidth = props.tileWidth;
    int tileHeight = props.tileHeight;

    // If the image type wraps,
    // Copy each tile's left edge to the previous tile's right edge
    // Each tile's height is still tileHeight - 1
    if (props.wrapX) {
        for (int row = 0; row < numRows; ++row) {
            for (int col = 0; col < numCols; ++col) {
                int nextCol = (col + 1) % numCols;
                for (int y = 0; y < (tileHeight - 1); ++y) {
                    tiles[row * numCols + col].px[(tileWidth - 1) + y * tileWidth] =
                        tiles[row * numCols + nextCol].px[y * tileWidth];
                }
            }
        }
    } else {
        // Don't wrap, copy the second to last column instead.
        for (int row = 0; row < numRows; ++row) {
            for (int col = 0; col < numCols - 1; ++col) {
                int nextCol = (col + 1) % numCols;
                for (int y = 0; y < (tileHeight - 1); ++y) {
                    tiles[row * numCols + col].px[(tileWidth - 1) + y * tileWidth] =
                        tiles[row * numCols + nextCol].px[y * tileWidth];
                }
            }
            for (int y = 0; y < (tileHeight - 1); ++y) {
                tiles[row * numCols + (numCols - 1)].px[(tileWidth - 1) + y * tileWidth] =
                    tiles[row * numCols + (numCols - 1)].px[(tileWidth - 2) + y * tileWidth];
            }
        }
    }

    // Copy each tile's top edge to the previous tile's bottom edge, EXCEPT for the bottom row, which
    // just duplicates its second-to-last row
    for (int row = 0; row < numRows; ++row) {
        if (row < numRows - 1) {
            for (int col = 0; col < numCols; ++col) {
                int nextRow = (row + 1) % numRows;
                for (int x = 0; x < tileWidth; ++x) {
                    tiles[row * numCols + col].px[x + (tileHeight - 1) * tileWidth] =
                        tiles[nextRow * numCols + col].px[x];
                }
            }
        }
        // For the last row of tiles, duplicate each one's second to last row
        else {
            for (int col = 0; col < numCols; ++col) {
                for (int x = 0; x < tileWidth; ++x) {
                    tiles[row * numCols + col].px[x + (tileHeight - 1) * tileWidth] =
                        tiles[row * numCols + col].px[x + (tileHeight - 2) * tileWidth];
                }
            }
        }
    }
}

static void init_tiles(rgba *image, bool expanded) {
    const ImageProps props = IMAGE_PROPERTIES[type][expanded];

    for (int row = 0; row < props.numRows; row++) {
        for (int col = 0; col < props.numCols; col++) {
            split_tile(col, row, image, expanded);
        }
    }

    // Expand the tiles to their full size
    if (!expanded) {
        expand_tiles(type);
    }
}

static void assign_tile_positions() {
    const ImageProps props = IMAGE_PROPERTIES[type][true];
    const size_t TILE_SIZE = props.tileWidth * props.tileHeight * sizeof(rgba);

    unsigned int newPos = 0;
    for (int i = 0; i < props.numRows * props.numCols; i++) {
        if (props.optimizePositions) {
            for (int j = 0; j < i; j++) {
                if (!tiles[j].useless && memcmp(tiles[j].px, tiles[i].px, TILE_SIZE) == 0) {
                    tiles[i].useless = 1;
                    tiles[i].pos = j;
                    break;
                }
            }
        }

        if (!tiles[i].useless) {
            tiles[i].pos = newPos;
            newPos++;
        }
    }
}

void write_tiles() {
    const ImageProps props = IMAGE_PROPERTIES[type][true];
    const char *name;

    switch (type) {
        case Skybox:
            name = skyboxName;
            break;
        case Cake:
            name = "cake";
            break;
        case CakeEU:
            name = "cake_eu";
            break;
        default:
            exit(EXIT_FAILURE);
    }

    for (int i = 0; i < props.numRows * props.numCols; i++) {
        if (!tiles[i].useless) {
            char path[PATH_MAX];
            int length =
                snprintf(path, sizeof(path), "%s/%s.%u.rgba16.png", writeDir, name, tiles[i].pos);
            if (length < 0 || (size_t) length >= sizeof(path)) {
                fprintf(stderr, "Tile output path is too long: %s\n", writeDir);
                exit(EXIT_FAILURE);
            }
            if (!rgba2png(path, tiles[i].px, props.tileWidth, props.tileHeight)) {
                fprintf(stderr, "Failed to write tile image: %s\n", path);
                exit(EXIT_FAILURE);
            }
        }
    }
}

static unsigned int get_index(TextureTile *t, unsigned int i) {
    if (t[i].useless) {
        i = t[i].pos;
    }
    return t[i].pos;
}

static void print_raw_data(FILE *cFile, TextureTile *tile) {
    ImageProps props = IMAGE_PROPERTIES[type][true];
    uint8_t raw[props.tileWidth * props.tileHeight * 2];
    int size = rgba2raw(raw, tile->px, props.tileWidth, props.tileHeight, 16);
    fprint_write_output(cFile, SKYCONV_ENCODING, raw, size);
}

/*
 * Palette entries come from the final RGBA16 words, so decoding preserves
 * the quantized colors and transparency used by the original texture.
 */
static int index_skybox_tile(const uint8_t *raw, size_t texels, uint8_t *indices,
                             uint16_t palette[256]) {
    int count = 0;
    for (size_t i = 0; i < texels; i++) {
        uint16_t color = (raw[2 * i] << 8) | raw[2 * i + 1];
        int index = 0;
        while (index < count && palette[index] != color) {
            index++;
        }
        if (index == count) {
            if (count == 256) {
                return 0;
            }
            palette[count++] = color;
        }
        indices[i] = index;
    }
    return count;
}

static void write_skybox_tile(FILE *cFile, TextureTile *tile) {
    enum { TILE_WIDTH = 32, TILE_HEIGHT = 32, TEXELS = TILE_WIDTH * TILE_HEIGHT };
    uint8_t raw[2 * TEXELS];
    uint8_t indices[TEXELS];
    uint16_t palette[256];
    rgba2raw(raw, tile->px, TILE_WIDTH, TILE_HEIGHT, 16);
    int colors = index_skybox_tile(raw, TEXELS, indices, palette);
    bool useCI4 = colors > 0 && colors <= 16;
    size_t indexedSize = useCI4 ? TEXELS / 2 : TEXELS;
    // A material list has six extra commands when it loads a palette.
    if (colors && indexedSize + 2 * colors + 6 * 8 >= sizeof(raw)) {
        colors = 0;
        useCI4 = false;
    }
    if (useCI4) {
        for (size_t i = 0; i < TEXELS; i += 2) {
            indices[i / 2] = (indices[i] << 4) | indices[i + 1];
        }
    }

    fprintf(cFile, "ALIGNED8 static const Texture %s_skybox_texture_%05X[] = {\n", skyboxName,
            tile->pos);
    fprint_write_output(cFile, SKYCONV_ENCODING, colors ? indices : raw,
                        colors ? indexedSize : sizeof(raw));
    fputs("};\n\n", cFile);
    if (colors) {
        fprintf(cFile, "ALIGNED8 static const u16 %s_skybox_palette_%05X[] = {\n", skyboxName,
                tile->pos);
        for (int color = 0; color < colors; color++) {
            fprintf(cFile, "0x%04X,%s", palette[color], color % 12 == 11 ? "\n" : "");
        }
        fputs("\n};\n\n", cFile);
    }

    fprintf(cFile, "static const Gfx %s_skybox_material_%05X[] = {\n", skyboxName, tile->pos);
    fputs("    gsDPPipeSync(),\n", cFile);
    fprintf(cFile, "    gsDPSetTextureLUT(%s),\n", colors ? "G_TT_RGBA16" : "G_TT_NONE");
    if (colors) {
        fprintf(cFile, "    gsDPLoadTLUT(%d, 256, %s_skybox_palette_%05X),\n", colors, skyboxName,
                tile->pos);
    }
    const char *load = useCI4 ? "gsDPLoadTextureBlock_4b" : "gsDPLoadTextureBlock";
    const char *format = colors ? "G_IM_FMT_CI" : "G_IM_FMT_RGBA";
    const char *size = colors ? "G_IM_SIZ_8b, " : "G_IM_SIZ_16b, ";
    fprintf(cFile,
            "    %s(%s_skybox_texture_%05X, %s, %s32, 32, 0, \n"
            "        G_TX_CLAMP, G_TX_CLAMP, 5, 5, G_TX_NOLOD, G_TX_NOLOD),\n",
            load, skyboxName, tile->pos, format, useCI4 ? "" : size);
    fputs("    gsSPEndDisplayList(),\n};\n\n", cFile);
}

static FILE *open_c_output(const char *prefix, const char *suffix) {
    char path[PATH_MAX];
    int length = snprintf(path, sizeof(path), "%s/%s%s", output, prefix, suffix);
    if (length < 0 || (size_t) length >= sizeof(path)) {
        fprintf(stderr, "C output path is too long: %s\n", output);
        exit(EXIT_FAILURE);
    }
    FILE *cFile = fopen(path, "w");
    if (cFile == NULL) {
        perror(path);
        exit(EXIT_FAILURE);
    }
    return cFile;
}

static void close_c_output(FILE *cFile) {
    bool writeFailed = ferror(cFile);
    if (fclose(cFile) != 0 || writeFailed) {
        fprintf(stderr, "Failed to write generated C in %s\n", output);
        exit(EXIT_FAILURE);
    }
}

static void write_skybox_c() {
    const ImageProps props = IMAGE_PROPERTIES[type][true];
    FILE *cFile = open_c_output(skyboxName, "_skybox.c");

    fprintf(cFile, "#include \"types.h\"\n\n#include \"make_const_nonconst.h\"\n\n");

    for (int i = 0; i < props.numRows * props.numCols; i++) {
        if (!tiles[i].useless) {
            write_skybox_tile(cFile, &tiles[i]);
        }
    }

    fprintf(cFile, "const Gfx *const %s_skybox_ptrlist[] = {\n", skyboxName);

    for (int row = 0; row < (8 * SKYBOX_SIZE); row++) {
        for (int col = 0; col < (10 * SKYBOX_SIZE); col++) {
            fprintf(cFile, "%s_skybox_material_%05X,\n", skyboxName,
                    get_index(tiles, row * (8 * SKYBOX_SIZE) + (col % (8 * SKYBOX_SIZE))));
        }
    }

    fputs("};\n\n", cFile);
    close_c_output(cFile);
}

static void write_cake_c() {
    FILE *cFile = open_c_output(type == CakeEU ? "cake_eu" : "cake", ".inc.c");
    int numTiles = TABLE_DIMENSIONS[type].cols * TABLE_DIMENSIONS[type].rows;

    if (type == CakeEU) {
        for (int i = 0; i < numTiles; ++i) {
            fprintf(cFile, "ALIGNED8 static const Texture cake_end_texture_eu_%d[] = {\n", i);
            print_raw_data(cFile, &tiles[i]);
            fputs("};\n\n", cFile);
        }
    } else {
        fprintf(cFile, "ALIGNED8 static const Texture cake_end_texture_data[] = {\n");
        for (int i = 0; i < numTiles; ++i) {
            print_raw_data(cFile, &tiles[i]);
            fputc(',', cFile);
            fputc('\n', cFile);
        }
        fputs("};\n\n", cFile);
    }

    close_c_output(cFile);
}

// input: the skybox tiles + the table = up to 64 32x32 images (rgba16) + 80 pointers (u32)
// some pointers point to duplicate entries
void combine_skybox(const char *input, const char *output) {
    enum { TABLE_COLS = 10, ROWS = 8, COLS = 8, TILE_BYTES = 32 * 32 * 2 };
    uint8_t table[ROWS * TABLE_COLS][4];
    rgba *sourceTiles[ROWS * COLS];
    size_t loaded = 0;

    FILE *file = fopen(input, "rb");
    if (file == NULL || fseek(file, 0, SEEK_END) != 0) {
        goto fail;
    }

    long fileSize = ftell(file);
    if (fileSize <= (long) sizeof(table)
        || fileSize > (long) (sizeof(table) + ROWS * COLS * TILE_BYTES)) {
        goto fail;
    }
    size_t tileBytes = (size_t) fileSize - sizeof(table);
    if (tileBytes % TILE_BYTES != 0 || fseek(file, 0, SEEK_SET) != 0) {
        goto fail;
    }

    while (loaded < tileBytes / TILE_BYTES) {
        uint8_t buf[TILE_BYTES];
        if (fread(buf, sizeof(buf), 1, file) != 1) {
            goto fail;
        }
        sourceTiles[loaded] = raw2rgba(buf, 32, 32, 16);
        if (sourceTiles[loaded] == NULL) {
            goto fail;
        }
        loaded++;
    }

    if (fread(table, sizeof(table), 1, file) != 1) {
        goto fail;
    }

    // Drop the overlap row and column from each tile for the editable PNG.
    rgba combined[31 * ROWS * 31 * COLS];
    uint32_t base = read_u32_be(table[0]);
    for (int i = 0; i < ROWS; i++) {
        for (int j = 0; j < COLS; j++) {
            uint32_t offset = read_u32_be(table[i * TABLE_COLS + j]) - base;
            size_t index = offset / TILE_BYTES;
            if (offset % TILE_BYTES != 0 || index >= loaded) {
                goto fail;
            }
            for (int y = 0; y < 31; y++) {
                for (int x = 0; x < 31; x++) {
                    combined[(i * 31 + y) * (31 * COLS) + (j * 31 + x)] =
                        sourceTiles[index][y * 32 + x];
                }
            }
        }
    }
    fclose(file);
    for (size_t i = 0; i < loaded; i++) {
        free(sourceTiles[i]);
    }
    if (!rgba2png(output, combined, 31 * COLS, 31 * ROWS)) {
        fprintf(stderr, "Failed to write skybox image.\n");
        exit(EXIT_FAILURE);
    }
    return;
fail:
    if (file != NULL) {
        fclose(file);
    }
    for (size_t i = 0; i < loaded; i++) {
        free(sourceTiles[i]);
    }
    fprintf(stderr, "Failed to read skybox binary.\n");
    exit(EXIT_FAILURE);
}

void combine_cakeimg(const char *input, const char *output, bool eu) {
    int cols = eu ? 5 : 4;
    int rows = eu ? 7 : 12;
    int tileWidth = eu ? 64 : 80;
    int tileHeight = eu ? 32 : 20;
    // The US tiles include a trailing overlap row and column.
    int copyWidth = tileWidth - !eu;
    int copyHeight = tileHeight - !eu;
    int width = cols * copyWidth;
    int height = rows * copyHeight;
    uint8_t buf[tileWidth * tileHeight * 2];
    rgba *combined = NULL;
    FILE *file = fopen(input, "rb");
    if (file == NULL) {
        goto fail;
    }
    combined = malloc(width * height * sizeof(*combined));
    if (combined == NULL) {
        goto fail;
    }
    for (int row = 0; row < rows; row++) {
        for (int col = 0; col < cols; col++) {
            if (fread(buf, sizeof(buf), 1, file) != 1) {
                goto fail;
            }
            rgba *tile = raw2rgba(buf, tileWidth, tileHeight, 16);
            if (tile == NULL) {
                goto fail;
            }
            for (int y = 0; y < copyHeight; y++) {
                rgba *dest = combined + (row * copyHeight + y) * width + col * copyWidth;
                memcpy(dest, tile + y * tileWidth, copyWidth * sizeof(*tile));
            }
            free(tile);
        }
    }
    fclose(file);
    bool written = rgba2png(output, combined, width, height);
    free(combined);
    if (!written) {
        fprintf(stderr, "Failed to write cake image.\n");
        exit(EXIT_FAILURE);
    }
    return;
fail:
    if (file != NULL) {
        fclose(file);
    }
    free(combined);
    fprintf(stderr, "Failed to read cake binary.\n");
    exit(EXIT_FAILURE);
}

// Modified from n64split
static void usage() {
    fprintf(stderr,
            "Usage: %s --type sky|cake|cake_eu {--combine INPUT OUTPUT | --split INPUT OUTPUT}\n"
            "\n"
            "Optional arguments:\n"
            " --write-tiles OUTDIR      Also create the individual tiles' PNG files\n",
            programName);
}

// Modified from n64split
static int parse_arguments(int argc, char *argv[]) {
    programName = argv[0];
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--combine") == 0 || strcmp(argv[i], "--split") == 0) {
            if (argc - i < 3 || mode != InvalidMode) {
                goto invalid;
            }

            mode = strcmp(argv[i], "--split") == 0 ? Split : Combine;
            input = argv[++i];
            output = argv[++i];
        } else if (strcmp(argv[i], "--type") == 0) {
            if (++i >= argc || type != InvalidType) {
                goto invalid;
            }

            if (strcmp(argv[i], "sky") == 0) {
                type = Skybox;
            } else if (strcmp(argv[i], "cake_eu") == 0 || strcmp(argv[i], "cake-eu") == 0) {
                type = CakeEU;
            } else if (strcmp(argv[i], "cake") == 0) {
                type = Cake;
            } else {
                goto invalid;
            }
        } else if (strcmp(argv[i], "--write-tiles") == 0) {
            if (++i >= argc || argv[i][0] == '-' || writeTiles) {
                goto invalid;
            }

            writeTiles = true;
            writeDir = argv[i];
        } else {
            goto invalid;
        }
    }
    if (mode == InvalidMode || type == InvalidType || (writeTiles && mode != Split)) {
        goto invalid;
    }

    return 1;
invalid:
    usage();
    return 0;
}

bool imageMatchesDimensions(int width, int height) {
    bool matchesDimensions = false;
    for (int expand = false; expand <= true; ++expand) {
        if (width == IMAGE_PROPERTIES[type][expand].imageWidth
            && height == IMAGE_PROPERTIES[type][expand].imageHeight) {
            matchesDimensions = true;
            expanded = expand;
            break;
        }
    }

    if (!matchesDimensions) {
        if (type != CakeEU) {
            fprintf(stderr,
                    "err: That type of image must be either %d x %d or %d x %d. Yours is %d x %d.\n",
                    IMAGE_PROPERTIES[type][false].imageWidth, IMAGE_PROPERTIES[type][false].imageHeight,
                    IMAGE_PROPERTIES[type][true].imageWidth, IMAGE_PROPERTIES[type][true].imageHeight,
                    width, height);
        } else {
            fprintf(stderr, "err: That type of image must be %d x %d. Yours is %d x %d.\n",
                    IMAGE_PROPERTIES[type][true].imageWidth, IMAGE_PROPERTIES[type][true].imageHeight,
                    width, height);
        }
        return false;
    }

    if (type == CakeEU) {
        expanded = true;
    }

    return true;
}

int main(int argc, char *argv[]) {
    if (parse_arguments(argc, argv) == false) {
        return EXIT_FAILURE;
    }

    if (type == Skybox && mode == Split) {
        // Extract the skybox's name (ie: bbh, bidw) from the input png
        const char *base = basename(input);
        const char *extension = strrchr(base, '.');
        size_t length = extension ? (size_t) (extension - base) : strlen(base);
        if (length == 0 || length >= sizeof(skyboxName)) {
            fprintf(stderr, "Invalid skybox name: %s\n", base);
            return EXIT_FAILURE;
        }
        memcpy(skyboxName, base, length);
        skyboxName[length] = '\0';
    }

    switch (mode) {
        case Combine:
            switch (type) {
                case Skybox:
                    combine_skybox(input, output);
                    break;
                case Cake:
                    combine_cakeimg(input, output, 0);
                    break;
                case CakeEU:
                    combine_cakeimg(input, output, 1);
                    break;
                default:
                    usage();
                    return EXIT_FAILURE;
                    break;
            }
            break;

        case Split: {
            int width, height;
            rgba *image = png2rgba(input, &width, &height);
            if (image == NULL) {
                fprintf(stderr, "err: Could not load image %s\n", input);
                return EXIT_FAILURE;
            }

            if (!imageMatchesDimensions(width, height)) {
                free(image);
                return EXIT_FAILURE;
            }

            allocate_tiles();

            init_tiles(image, expanded);
            switch (type) {
                case Skybox:
                    assign_tile_positions();
                    write_skybox_c();
                    break;
                case Cake:
                case CakeEU:
                    assign_tile_positions();
                    write_cake_c();
                    break;
                default:
                    fprintf(stderr, "err: Unknown image type.\n");
                    return EXIT_FAILURE;
                    break;
            }

            if (writeTiles) {
                write_tiles();
            }
            free_tiles();
            free(image);
        } break;
        default:
            usage();
            return EXIT_FAILURE;
            break;
    }

    return EXIT_SUCCESS;
}
