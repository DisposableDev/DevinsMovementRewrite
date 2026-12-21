/**
--------------Puppyprint 1.0 by Fazana--------------
Includes a few printing functions to fit any purpose.
Use print_set_envcolour to let successive labels share the current environment colour.
With Debug Mode enabled, L + D-pad Up toggles the profiler. L opens the page selector.

- Collision marks the time it takes to generate and process collision.
- Behaviour marks the time it takes for objects to perform their behaviours. This excludes collision.
- Graph measures the time it takes to process the node graphs, which is all the 3D geometry and
rendering.
- Audio measures the time it takes to process the audio samples, this excludes time spent loading.
- DMA measures the time it takes to load things. In Vanilla, Mario's animations and audio samples are
loaded from ROM as needed.
**/

#include <ultra64.h>

#include "config.h"
#include "seq_ids.h"
#include "game_init.h"
#include "main.h"
#include "game_options_runtime.h"
#include "sound_init.h"
#include "memory.h"
#include "print.h"
#include "string.h"
#include "stdarg.h"
#include "printf.h"
#include "engine/math_util.h"
#include "engine/behavior_script.h"
#include "camera.h"
#include "puppyprint.h"
#include "collision_profile.h"
#include "collision_mesh_benchmark.h"
#include "level_update.h"
#include "object_list_processor.h"
#include "engine/surface_load.h"
#include "engine/persistent_surfaces.h"
#include "audio/data.h"
#include "audio/external.h"
#include "audio/heap.h"
#include "audio/load.h"
#include "hud.h"
#include "debug_box.h"
#include "color_presets.h"
#include "buffers/buffers.h"
#include "profiling.h"
#include "segment_names.h"
#include "segment_symbols.h"
#include "mario_actions_moving.h"
#include "mario_character.h"
#include "level_select.h"

#ifdef PUPPYPRINT

#define TAB_WIDTH 16

#ifdef ENABLE_CREDITS_BENCHMARK
u8 fDebug = TRUE;
#else
u8 fDebug = FALSE;
#endif
u8 sPuppyprintTextBuffer[PUPPYPRINT_DEFERRED_BUFFER_SIZE];
u32 sPuppyprintTextBufferPos; // Location in the buffer of puppyprint deferred text.
ColorRGBA gCurrEnvCol;

#ifdef PUPPYPRINT_DEBUG

s8 logViewer = FALSE;
u8 sPPDebugPage = 0;
u8 sDebugMenu = FALSE;
u8 sDebugOption = 0;
s32 mempool;
static s32 gPPSegScroll;
struct CallCounter gPuppyCallCounter;

// Resident allocations and the most recent segment loads are separate from the
// pool's free-space measurement. Their sizes need not add up to the used total.
enum RamRow {
    RAM_BUFFERS,
    RAM_MAIN,
    RAM_ENGINE,
    RAM_FRAMEBUFFERS,
    RAM_ZBUFFER,
    RAM_POOLS,
    RAM_COLLISION,
    RAM_AUDIO,
    RAM_FIRST_SEGMENT,
};

#define SEGMENT_ROW(segment) (RAM_FIRST_SEGMENT + (segment) - SEGMENT_SEGMENT2)
static const char sRamNames[][16] = {
    [RAM_BUFFERS] = "Buffers",
    [RAM_MAIN] = "Main",
    [RAM_ENGINE] = "Engine",
    [RAM_FRAMEBUFFERS] = "Framebuffers",
    [RAM_ZBUFFER] = "ZBuffer",
    [RAM_POOLS] = "Pool payloads",
    [RAM_COLLISION] = "Collision",
    [RAM_AUDIO] = "Audio Heap",
    [SEGMENT_ROW(SEGMENT_SEGMENT2)] = "HUD",
    [SEGMENT_ROW(SEGMENT_COMMON1_YAY0)] = "Common1 GFX",
    [SEGMENT_ROW(SEGMENT_GROUP0_YAY0)] = "Group0 GFX",
    [SEGMENT_ROW(SEGMENT_GROUPA_YAY0)] = "GroupA GFX",
    [SEGMENT_ROW(SEGMENT_GROUPB_YAY0)] = "GroupB GFX",
    [SEGMENT_ROW(SEGMENT_LEVEL_DATA)] = "Level GFX",
    [SEGMENT_ROW(SEGMENT_COMMON0_YAY0)] = "Common0 GFX",
    [SEGMENT_ROW(SEGMENT_TEXTURE)] = "Textures",
    [SEGMENT_ROW(SEGMENT_SKYBOX)] = "Skybox",
    [SEGMENT_ROW(SEGMENT_EFFECT_YAY0)] = "Effects",
    [SEGMENT_ROW(SEGMENT_GROUPA_GEO)] = "GroupA Geo",
    [SEGMENT_ROW(SEGMENT_GROUPB_GEO)] = "GroupB Geo",
    [SEGMENT_ROW(SEGMENT_AREA_DATA)] = "Area GFX",
    [SEGMENT_ROW(SEGMENT_COMMON0_GEO)] = "Common0 Geo",
    [SEGMENT_ROW(SEGMENT_LEVEL_ENTRY)] = "Entry",
    [SEGMENT_ROW(SEGMENT_MARIO_ANIMS)] = "Mario Anims",
    [SEGMENT_ROW(SEGMENT_LEVEL_SCRIPT)] = "Level Geo",
    [SEGMENT_ROW(SEGMENT_BEHAVIOR_DATA)] = "Bhv Scripts",
    [SEGMENT_ROW(SEGMENT_MENU_INTRO)] = "Menu",
    [SEGMENT_ROW(SEGMENT_GLOBAL_LEVEL_SCRIPT)] = "Level Scripts",
    [SEGMENT_ROW(SEGMENT_COMMON1_GEO)] = "Common1 Geo",
    [SEGMENT_ROW(SEGMENT_GROUP0_GEO)] = "Group0 Geo",
    [SEGMENT_ROW(SEGMENT_DEMO_INPUTS)] = "Demos",
};
static u32 sRamBytes[ARRAY_COUNT(sRamNames)];

void set_segment_memory_printout(u32 segment, u32 amount) {
    if (segment >= SEGMENT_SEGMENT2 && segment <= SEGMENT_DEMO_INPUTS) {
        sRamBytes[SEGMENT_ROW(segment)] = amount;
    }
}

static void puppyprint_calculate_ram_usage(void) {
    sRamBytes[RAM_BUFFERS] =
        (uintptr_t) _buffersSegmentBssEnd - (uintptr_t) _buffersSegmentBssStart - gAudioHeapSize;
    sRamBytes[RAM_MAIN] = (uintptr_t) _engineSegmentStart - (uintptr_t) _mainSegmentStart;
    sRamBytes[RAM_ENGINE] = (uintptr_t) _engineSegmentBssEnd - (uintptr_t) _engineSegmentStart;
    sRamBytes[RAM_FRAMEBUFFERS] =
        (uintptr_t) _framebuffersSegmentBssEnd - (uintptr_t) _framebuffersSegmentBssStart;
    sRamBytes[RAM_ZBUFFER] = (uintptr_t) _zbufferSegmentBssEnd - (uintptr_t) _zbufferSegmentBssStart;
    // The object pool is recreated on each level load. Count the current pool only.
    sRamBytes[RAM_POOLS] = (gEffectsMemoryPool != NULL ? EFFECTS_MEMORY_POOL : 0)
                           + (gObjectMemoryPool != NULL ? OBJECT_MEMORY_POOL : 0);
    sRamBytes[RAM_COLLISION] =
        ((uintptr_t) gCurrStaticSurfacePoolEnd - (uintptr_t) gCurrStaticSurfacePool)
        + ((uintptr_t) gDynamicSurfacePoolEnd - (uintptr_t) gDynamicSurfacePool);
    sRamBytes[RAM_AUDIO] = gAudioHeapSize;
}

#ifdef PUPPYPRINT_DEBUG_CYCLES
#define CYCLE_CONV
#define RDP_CYCLE_CONV(x) (x)
#else
#define CYCLE_CONV OS_CYCLES_TO_USEC
#define RDP_CYCLE_CONV(x) ((10 * (x)) / 625) // 62.5 million cycles per frame
#endif

// Audio pool and timing colours.
static const ColorRGB colourChart[] = {
    { 255, 0, 0 },     { 63, 63, 255 },   { 0, 255, 0 },     { 255, 255, 0 },   { 255, 0, 255 },
    { 255, 127, 0 },   { 0, 255, 255 },   { 51, 255, 51 },   { 255, 153, 153 }, { 204, 0, 102 },
    { 0, 153, 153 },   { 153, 255, 153 }, { 127, 127, 255 }, { 255, 127, 255 }, { 218, 165, 32 },
    { 107, 142, 35 },  { 188, 143, 143 }, { 210, 105, 30 },  { 154, 205, 50 },  { 165, 42, 42 },
    { 255, 105, 180 }, { 139, 69, 19 },   { 250, 240, 230 }, { 95, 158, 160 },  { 60, 179, 113 },
    { 255, 69, 0 },    { 128, 0, 0 },     { 216, 191, 216 }, { 244, 164, 96 },  { 176, 196, 222 },
    { 255, 255, 255 }
};

static void print_ram_overview(void) {
    char textBytes[64];
    s32 y = 56 - gPPSegScroll;
    u32 ramSize = game_rdram_size();
    u32 freeRam = main_pool_available();
    f32 freePercent = ((f32) freeRam / ramSize) * 100.0f;
    u8 rows[ARRAY_COUNT(sRamBytes)];
    s32 count = 0;

    puppyprint_calculate_ram_usage();
    // Sort only the nonempty row indices. Keep the byte counts indexed by segment.
    for (s32 i = 0; i < ARRAY_COUNT(sRamBytes); i++) {
        if (sRamBytes[i] == 0) {
            continue;
        }
        s32 pos = count++;
        while (pos > 0 && sRamBytes[rows[pos - 1]] < sRamBytes[i]) {
            rows[pos] = rows[pos - 1];
            pos--;
        }
        rows[pos] = i;
    }

    prepare_blank_box();
    render_blank_box(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0, 0, 0, 168);
    finish_blank_box();

    print_set_envcolour(255, 255, 255, 255);
    sprintf(textBytes, "Total:");
    print_small_text_light(24, 16 - gPPSegScroll, textBytes, PRINT_TEXT_ALIGN_LEFT, PRINT_ALL,
                           FONT_DEFAULT);
    sprintf(textBytes, "0x%06X", ramSize);
    print_small_text_light(SCREEN_WIDTH / 2, 16 - gPPSegScroll, textBytes, PRINT_TEXT_ALIGN_CENTRE,
                           PRINT_ALL, FONT_DEFAULT);
    sprintf(textBytes, "0x%X", mempool);
    print_small_text_light(SCREEN_WIDTH - 24, 16 - gPPSegScroll, textBytes, PRINT_TEXT_ALIGN_RIGHT,
                           PRINT_ALL, FONT_DEFAULT);
    sprintf(textBytes, "Used:");
    print_small_text_light(24, 28 - gPPSegScroll, textBytes, PRINT_TEXT_ALIGN_LEFT, PRINT_ALL,
                           FONT_DEFAULT);
    sprintf(textBytes, "0x%06X", ramSize - freeRam);
    print_small_text_light(SCREEN_WIDTH / 2, 28 - gPPSegScroll, textBytes, PRINT_TEXT_ALIGN_CENTRE,
                           PRINT_ALL, FONT_DEFAULT);
    sprintf(textBytes, "(%2.3f%%)", 100.0f - freePercent);
    print_small_text_light(SCREEN_WIDTH - 24, 28 - gPPSegScroll, textBytes, PRINT_TEXT_ALIGN_RIGHT,
                           PRINT_ALL, FONT_DEFAULT);
    sprintf(textBytes, "Free:");
    print_small_text_light(24, 40 - gPPSegScroll, textBytes, PRINT_TEXT_ALIGN_LEFT, PRINT_ALL,
                           FONT_DEFAULT);
    sprintf(textBytes, "0x%X", freeRam);
    print_small_text_light(SCREEN_WIDTH / 2, 40 - gPPSegScroll, textBytes, PRINT_TEXT_ALIGN_CENTRE,
                           PRINT_ALL, FONT_DEFAULT);
    sprintf(textBytes, "(%2.3f%%)", freePercent);
    print_small_text_light(SCREEN_WIDTH - 24, 40 - gPPSegScroll, textBytes, PRINT_TEXT_ALIGN_RIGHT,
                           PRINT_ALL, FONT_DEFAULT);
    for (s32 i = 0; i < count && y < SCREEN_HEIGHT; i++, y += 12) {
        if (y <= 0) {
            continue;
        }
        u8 row = rows[i];
        sprintf(textBytes, "%s:", sRamNames[row]);
        print_small_text_light(24, y, textBytes, PRINT_TEXT_ALIGN_LEFT, PRINT_ALL, FONT_DEFAULT);
        sprintf(textBytes, "0x%X", sRamBytes[row]);
        print_small_text_light(SCREEN_WIDTH / 2, y, textBytes, PRINT_TEXT_ALIGN_CENTRE, PRINT_ALL,
                               FONT_DEFAULT);
        sprintf(textBytes, "(%2.3f%%)", ((f32) sRamBytes[row] / ramSize) * 100.0f);
        print_small_text_light(SCREEN_WIDTH - 24, y, textBytes, PRINT_TEXT_ALIGN_RIGHT, PRINT_ALL,
                               FONT_DEFAULT);
    }
}

static const char *audioPoolNames[NUM_AUDIO_POOLS] = {
    "Audio Init Pool:\t\t\t\t  ",  "Notes And Buffers Pool:\t  ",  "Persistent Sequence Pool:  ",
    "Persistent Bank Pool:\t\t  ", "Temporary Sequence Pool:\t  ", "Temporary Bank Pool:\t\t  ",
#ifdef BETTER_REVERB
    "Better Reverb Pool:\t\t  ",
#endif
};

#ifdef AUDIO_PROFILING
static const char *audioBenchmarkNames[PROFILER_TIME_SUB_AUDIO_END - PROFILER_TIME_SUB_AUDIO_START] = {
    "Sequence Processing:\t  ",    "  Script Parsing:\t\t\t    ", "  Reclaim Notes:\t\t\t    ",
    "  Note Processing:\t\t    ",  "Synthesis:\t\t\t\t\t  ",      "  Note Processing:\t\t    ",
    "  Envelopes / Reverb:\t    ", "  Audio DMAs:\t\t\t\t    ",   "Audio Update:\t\t\t\t  "
};

STATIC_ASSERT(ARRAY_COUNT(audioBenchmarkNames)
                  == PROFILER_TIME_SUB_AUDIO_END - PROFILER_TIME_SUB_AUDIO_START,
              "audioBenchmarkNames has incorrect number of entries!");
#endif

static void print_audio_ram_overview(s32 x, char *textBytes) {
    s32 percentage = 0;
    s32 y = SCREEN_HEIGHT - 6;
    s32 totalMemory[2] = { 0, 0 };
    s32 audioPoolSizes[NUM_AUDIO_POOLS][2];

    puppyprint_get_allocated_pools(audioPoolSizes[0]);

    for (s8 i = NUM_AUDIO_POOLS - 1; i >= 0; i--) {
        y -= 12;

        if (audioPoolSizes[i][0] == 0) {
            percentage = 1000;
        } else {
            percentage = (((s64) audioPoolSizes[i][1] * 1000) / audioPoolSizes[i][0]);
        }

        sprintf(textBytes, "  %s%X / %X (%d.%d%%)", audioPoolNames[i], audioPoolSizes[i][1],
                audioPoolSizes[i][0], percentage / 10, percentage % 10);

        print_set_envcolour(colourChart[i][0], colourChart[i][1], colourChart[i][2], 255);
        print_small_text_light(x, y, textBytes, PRINT_TEXT_ALIGN_LEFT, PRINT_ALL, FONT_OUTLINE);

        totalMemory[0] += audioPoolSizes[i][0];
        totalMemory[1] += audioPoolSizes[i][1];
    }
    y -= 12;

    if (totalMemory[0] == 0) {
        percentage = 0;
    } else {
        percentage = (((s64) totalMemory[1] * 1000) / totalMemory[0]);
    }
    if (totalMemory[0] == gAudioHeapSize) {
        sprintf(textBytes, "TOTAL AUDIO MEMORY:\t\t%X / %X (%d.%d%%)", totalMemory[1], totalMemory[0],
                percentage / 10, percentage % 10);
    } else {
        sprintf(textBytes, "TOTAL AUDIO MEMORY:\t\t%X / %X (Incorrect!)", totalMemory[1],
                totalMemory[0]);
    }

    print_set_envcolour(255, 255, 255, 255);
    print_small_text_light(x, y, textBytes, PRINT_TEXT_ALIGN_LEFT, PRINT_ALL, FONT_OUTLINE);
}

static void print_audio_overview(void) {
    char textBytes[128];
    const s32 x = 12;
    s32 y = 6;
    u32 us;
    u32 percentInt;
    u32 percentDec;

    prepare_blank_box();
    render_blank_box(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 64, 64, 64, 95);
    finish_blank_box();

    us = OS_CYCLES_TO_USEC(all_profiling_data[PROFILER_TIME_AUDIO].total / PROFILING_BUFFER_SIZE) * 2;
    percentInt = us / 33;
    percentDec = percentInt % 10;
    percentInt /= 10;

    sprintf(textBytes, "TOTAL AUDIO CPU:\t\t%d (%d.%d%%)", us, percentInt, percentDec);

    print_set_envcolour(255, 255, 255, 255);
    print_small_text_light(x, y, textBytes, PRINT_TEXT_ALIGN_LEFT, PRINT_ALL, FONT_OUTLINE);

#ifdef AUDIO_PROFILING
    for (s32 i = 0; i < ARRAY_COUNT(audioBenchmarkNames); i++) {
        y += 12;

        us = OS_CYCLES_TO_USEC(all_profiling_data[PROFILER_TIME_SUB_AUDIO_START + i].total
                               / PROFILING_BUFFER_SIZE)
             * 2;

        if (audioBenchmarkNames[i][0] != ' ') {
            percentInt = us / 33;
            percentDec = percentInt % 10;
            percentInt /= 10;
            sprintf(textBytes, "  %s%d (%d.%d%%)", audioBenchmarkNames[i], us, percentInt, percentDec);
        } else {
            sprintf(textBytes, "  %s%d", audioBenchmarkNames[i], us);
        }

        print_set_envcolour(colourChart[NUM_AUDIO_POOLS + i][0], colourChart[NUM_AUDIO_POOLS + i][1],
                            colourChart[NUM_AUDIO_POOLS + i][2], 255);
        print_small_text_light(x, y, textBytes, PRINT_TEXT_ALIGN_LEFT, PRINT_ALL, FONT_OUTLINE);
    }
#else
    print_set_envcolour(255, 95, 95, 255);
    print_small_text(
        x + 8, y + 12,
        "Verbose audio profiling is disabled!\nPlease toggle the <COL_7F7FFFFF>AUDIO PROFILING<COL_--------> define\n"
        "In <COL_FFFF1FFF>profiling.h<COL_-------->.",
        PRINT_TEXT_ALIGN_LEFT, PRINT_ALL, FONT_OUTLINE);
#endif

    print_audio_ram_overview(x, textBytes);
}

char consoleLogTable[LOG_BUFFER_SIZE][255];

void append_puppyprint_log(const char *str, ...) {
    char textBytes[sizeof(consoleLogTable[0])];
    va_list arguments;
    va_start(arguments, str);
    s32 length = format_text_buffer(textBytes, sizeof(textBytes), str, arguments);
    va_end(arguments);
    if (length == 0) {
        return;
    }
#ifdef UNF
    osSyncPrintf("%s", textBytes);
#endif
    for (u8 i = 0; i < LOG_BUFFER_SIZE - 1; i++) {
        memcpy(consoleLogTable[i], consoleLogTable[i + 1], sizeof(consoleLogTable[i]));
    }
    memcpy(consoleLogTable[LOG_BUFFER_SIZE - 1], textBytes, length + 1);
}

#define LINE_HEIGHT (8 + ((LOG_BUFFER_SIZE - 1) * 12))
void print_console_log(void) {
    prepare_blank_box();
    render_blank_box(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0, 0, 0, 96);
    finish_blank_box();

    for (u8 i = 0; i < LOG_BUFFER_SIZE; i++) {
        if (consoleLogTable[i][0] == '\0') {
            continue;
        }
        print_small_text_light(16, (LINE_HEIGHT - (i * 12)), consoleLogTable[i], PRINT_TEXT_ALIGN_LEFT,
                               PRINT_ALL, FONT_DEFAULT);
    }
}
#undef LINE_HEIGHT

extern u8 viewCycle;

#if COLLISION_PROFILING && defined(USE_PROFILER)
static void puppyprint_render_collision_profile(void) {
    static const char *visitNames[] = { "Floor", "Wall",       "Ceiling",    "Water",
                                        "Ray",   "Mario prep", "Water edge", "Object sweep" };
    char text[256];
    const u32 *peak = gCollisionProfile.peak;

    sprintf(text, "FPS %.2f", profiler_get_fps());
    print_small_text_light(16, 20, text, PRINT_TEXT_ALIGN_LEFT, PRINT_ALL, FONT_OUTLINE);
    sprintf(text, "Avg %uf / capture peak", gCollisionProfile.frameCount);
    print_small_text_light(16, 32, text, PRINT_TEXT_ALIGN_LEFT, PRINT_ALL, FONT_OUTLINE);
    for (s32 metric = COLLISION_PROFILE_FLOOR_NODES; metric <= COLLISION_PROFILE_OBJECT_SWEEP_NODES;
         metric++) {
        sprintf(text, "%s %u/%u", visitNames[metric], collision_profile_average(metric), peak[metric]);
        print_small_text_light(16, 44 + metric * 10, text, PRINT_TEXT_ALIGN_LEFT, PRINT_ALL,
                               FONT_OUTLINE);
    }

    sprintf(text, "Published avg / peak\nModels %u/%u\nFaces %u/%u\nLinks %u/%u",
            collision_profile_average(COLLISION_PROFILE_DYNAMIC_MODELS),
            peak[COLLISION_PROFILE_DYNAMIC_MODELS],
            collision_profile_average(COLLISION_PROFILE_DYNAMIC_SURFACES),
            peak[COLLISION_PROFILE_DYNAMIC_SURFACES],
            collision_profile_average(COLLISION_PROFILE_DYNAMIC_NODES),
            peak[COLLISION_PROFILE_DYNAMIC_NODES]);
    print_small_text_light(16, 130, text, PRINT_TEXT_ALIGN_LEFT, PRINT_ALL, FONT_OUTLINE);

    sprintf(text,
            "Pool bytes\nStatic %u\nDynamic %u/%u\nLimit %u\n\nus avg / peak\nCollision %u/%u\nMain "
            "CPU %u/%u\nLoad %u/%u\nClear %u/%u",
            gTotalStaticSurfaceData, collision_profile_average(COLLISION_PROFILE_DYNAMIC_BYTES),
            peak[COLLISION_PROFILE_DYNAMIC_BYTES], DYNAMIC_SURFACE_POOL_SIZE,
            (u32) OS_CYCLES_TO_USEC(collision_profile_average(COLLISION_PROFILE_COLLISION_TICKS)),
            (u32) OS_CYCLES_TO_USEC(peak[COLLISION_PROFILE_COLLISION_TICKS]),
            (u32) OS_CYCLES_TO_USEC(collision_profile_average(COLLISION_PROFILE_MAIN_CPU_TICKS)),
            (u32) OS_CYCLES_TO_USEC(peak[COLLISION_PROFILE_MAIN_CPU_TICKS]),
            (u32) OS_CYCLES_TO_USEC(collision_profile_average(COLLISION_PROFILE_DYNAMIC_BUILD_TICKS)),
            (u32) OS_CYCLES_TO_USEC(peak[COLLISION_PROFILE_DYNAMIC_BUILD_TICKS]),
            (u32) OS_CYCLES_TO_USEC(collision_profile_average(COLLISION_PROFILE_DYNAMIC_CLEAR_TICKS)),
            (u32) OS_CYCLES_TO_USEC(peak[COLLISION_PROFILE_DYNAMIC_CLEAR_TICKS]));
    print_small_text_light(SCREEN_WIDTH - 16, 44, text, PRINT_TEXT_ALIGN_RIGHT, PRINT_ALL,
                           FONT_OUTLINE);
    sprintf(text, "Retained %u meshes: %u/%u B", persistent_surfaces_published_meshes(),
            persistent_surfaces_used_bytes(), persistent_surfaces_reserved_bytes());
    print_small_text_light(16, 174, text, PRINT_TEXT_ALIGN_LEFT, PRINT_ALL, FONT_OUTLINE);
    print_small_text_light(16, 184, "Reopen this page to reset peaks", PRINT_TEXT_ALIGN_LEFT, PRINT_ALL,
                           FONT_OUTLINE);
}
#endif

void puppyprint_render_collision(void) {
    if (!collision_mesh_benchmark_render()) {
#if COLLISION_PROFILING && defined(USE_PROFILER)
        puppyprint_render_collision_profile();
#else
        char textBytes[224];
        sprintf(textBytes,
                "Static Pool Size: 0x%X\nDynamic Pool Size: 0x%X\nDynamic Pool Used: 0x%X\nSurfaces "
                "Allocated: %d\nNodes Allocated: %d\nRetained Meshes: %u\nRetained Bytes: %u/%u",
                gTotalStaticSurfaceData, DYNAMIC_SURFACE_POOL_SIZE,
                (uintptr_t) gDynamicSurfacePoolEnd - (uintptr_t) gDynamicSurfacePool,
                gSurfacesAllocated, gSurfaceNodesAllocated, persistent_surfaces_published_meshes(),
                persistent_surfaces_used_bytes(), persistent_surfaces_reserved_bytes());
        print_small_text_light(SCREEN_WIDTH - 16, 60, textBytes, PRINT_TEXT_ALIGN_RIGHT, PRINT_ALL, 1);
#endif
    }

#ifdef VISUAL_DEBUG
    print_small_text_light(160, (SCREEN_HEIGHT - 42), "Use the dpad to toggle visual collision modes",
                           PRINT_TEXT_ALIGN_CENTRE, PRINT_ALL, FONT_OUTLINE);
    switch (viewCycle) {
        case 0:
            print_small_text_light(160, (SCREEN_HEIGHT - 32), "Current view: None",
                                   PRINT_TEXT_ALIGN_CENTRE, PRINT_ALL, FONT_OUTLINE);
            break;
        case 1:
            print_small_text_light(160, (SCREEN_HEIGHT - 32), "Current view: Hitboxes",
                                   PRINT_TEXT_ALIGN_CENTRE, PRINT_ALL, FONT_OUTLINE);
            break;
        case 2:
            print_small_text_light(160, (SCREEN_HEIGHT - 32), "Current view: Surfaces",
                                   PRINT_TEXT_ALIGN_CENTRE, PRINT_ALL, FONT_OUTLINE);
            break;
        case 3:
            print_small_text_light(160, (SCREEN_HEIGHT - 32), "Current view: Hitboxes and Surfaces",
                                   PRINT_TEXT_ALIGN_CENTRE, PRINT_ALL, FONT_OUTLINE);
            break;
    }

    hitboxView = ((viewCycle == 1) || (viewCycle == 3));
    surfaceView = ((viewCycle == 2) || (viewCycle == 3));
#endif
}

extern void print_fps(s32 x, s32 y);

void print_basic_profiling(void) {
    char textBytes[90];
    u32 cpuTime = profiler_get_cpu_microseconds();
    u32 rspTime = profiler_get_rsp_microseconds();
    u32 rdpTime = profiler_get_rdp_microseconds();
    print_fps(16, 40);
    sprintf(textBytes, "CPU: %dus (%d%%)\nRSP: %dus (%d%%)\nRDP: %dus (%d%%)", cpuTime, (cpuTime / 333),
            rspTime, (rspTime / 333), rdpTime, (rdpTime / 333));
    print_small_text_light(16, 52, textBytes, PRINT_TEXT_ALIGN_LEFT, PRINT_ALL, FONT_OUTLINE);
}

void puppyprint_render_standard(void) {
    char textBytes[128];

    sprintf(
        textBytes,
        "Matrix Muls: %d\n\nCollision Checks\nFloors: %d\nWalls: %d\nCeilings: %d\n Water: %d\nRaycasts: %d",
        gPuppyCallCounter.matrix, gPuppyCallCounter.collision_floor, gPuppyCallCounter.collision_wall,
        gPuppyCallCounter.collision_ceil, gPuppyCallCounter.collision_water,
        gPuppyCallCounter.collision_raycast);
    print_small_text_light(SCREEN_WIDTH - 16, 32, textBytes, PRINT_TEXT_ALIGN_RIGHT, PRINT_ALL,
                           FONT_OUTLINE);
}

void puppyprint_render_minimal(void) {
    print_basic_profiling();
}

#define STUB_LEVEL(textname, _1, _2, _3, _4, _5, _6, _7, _8) textname,
#define DEFINE_LEVEL(textname, _1, _2, _3, _4, _5, _6, _7, _8, _9, _10) textname,

static const char sLevelNames[][32] = {
#include "levels/level_defines.h"
};
#undef STUB_LEVEL
#undef DEFINE_LEVEL

static s16 sLevelSelectOption = 0;
static s8 sLevelSelectOptionWarp = 0;
u8 gPuppyWarp = 0;
u8 gPuppyWarpArea = 0;

#define DEBUG_DPAD_REPEAT_DELAY_FRAMES MENU_SCROLL_REPEAT_DELAY_FRAMES

static u16 sDebugHeldDpad;
static u16 sDebugManualDirections;
static u8 sDebugRepeatTimer;

static u16 puppyprint_debug_dpad_buttons(u16 pressed, u16 held) {
    u16 direction = held & (U_JPAD | D_JPAD | L_JPAD | R_JPAD);
    sDebugManualDirections = pressed & (U_JPAD | D_JPAD | L_JPAD | R_JPAD);

    // Fresh presses retain their immediate step; changed/released chords restart the delay.
    if (direction == 0 || direction != sDebugHeldDpad
        || (pressed & (U_JPAD | D_JPAD | L_JPAD | R_JPAD))) {
        sDebugHeldDpad = direction;
        sDebugRepeatTimer = DEBUG_DPAD_REPEAT_DELAY_FRAMES;
        return pressed;
    }
    if (sDebugRepeatTimer > 0) {
        sDebugRepeatTimer--;
    }
    if (sDebugRepeatTimer == 0) {
        sDebugRepeatTimer = DEBUG_DPAD_REPEAT_INTERVAL_FRAMES;
        pressed |= direction;
    }
    return pressed;
}

// The same navigation step clamps repeats and wraps deliberate presses.
static s32 puppyprint_debug_move(s32 option, s32 count, u16 buttons, u16 backward, u16 forward) {
    u16 direction = buttons & (backward | forward);
    if (direction == backward) {
        if (option > 0) {
            option--;
        } else if (sDebugManualDirections & backward) {
            option = count - 1;
        }
    } else if (direction == forward) {
        if (option + 1 < count) {
            option++;
        } else if (sDebugManualDirections & forward) {
            option = 0;
        }
    }
    return option;
}

static void puppyprint_update_level_select(u16 buttons) {
    sLevelSelectOption =
        puppyprint_debug_move(sLevelSelectOption, LEVEL_SELECT_COUNT, buttons, U_JPAD, D_JPAD);
    s32 level = sLevelSelectOrder[sLevelSelectOption];
    s32 count = level_select_warp_count(level);
    if (sLevelSelectOptionWarp >= count) {
        sLevelSelectOptionWarp = 0;
    }
    sLevelSelectOptionWarp =
        puppyprint_debug_move(sLevelSelectOptionWarp, count, buttons, L_JPAD, R_JPAD);
    if (buttons & A_BUTTON) {
        sPPDebugPage = 0;
        gPuppyWarp = level;
        gPuppyWarpArea = level_select_warp_area(level, sLevelSelectOptionWarp);
    }
}

void puppyprint_level_select_menu(void) {
    s32 posY;
    // Keep two levels on either side of the highlight while scrolling.
    static s32 yOffset;
    if (sLevelSelectOption < yOffset + 2) {
        yOffset = sLevelSelectOption - 2;
    } else if (sLevelSelectOption > yOffset + 6) {
        yOffset = sLevelSelectOption - 6;
    }
    if (yOffset < 0) {
        yOffset = 0;
    }
    if (yOffset > LEVEL_SELECT_COUNT - 9) {
        yOffset = LEVEL_SELECT_COUNT - 9;
    }
    char textBytes[sizeof(sLevelNames[0]) + 8];
    prepare_blank_box();
    render_blank_box_rounded((SCREEN_WIDTH / 2) - 120, (SCREEN_HEIGHT / 2) - 60,
                             (SCREEN_WIDTH / 2) + 120, (SCREEN_HEIGHT / 2) + 60, 0, 0, 0, 160);
    finish_blank_box();
    print_small_text_light(SCREEN_WIDTH / 2, (SCREEN_HEIGHT / 2) - 58, "Pick a level",
                           PRINT_TEXT_ALIGN_CENTRE, PRINT_ALL, FONT_DEFAULT);
    print_small_text_light(SCREEN_WIDTH / 2, (SCREEN_HEIGHT / 2) + 64,
                           "Dpad Left/Right: Destination / A: Warp\n"
                           "Uses a valid entrance automatically.\nYellow is current level.",
                           PRINT_TEXT_ALIGN_CENTRE, PRINT_ALL, FONT_OUTLINE);
    for (s32 i = 0; i < LEVEL_SELECT_COUNT; i++) {
        s32 level = sLevelSelectOrder[i];
        posY = ((i - yOffset) * 10);
        if (posY < 0 || posY > 84) {
            continue;
        }
        if (sLevelSelectOption == i) {
            if (level_select_warp_count(level) > 1) {
                sprintf(textBytes, "%s - %d", sLevelNames[level - 1], sLevelSelectOptionWarp + 1);
            } else {
                sprintf(textBytes, "%s", sLevelNames[level - 1]);
            }
            print_set_envcolour(0xFF, 0x40, 0x40, 0xFF);
        } else if (gCurrLevelNum == level) {
            sprintf(textBytes, "%s", sLevelNames[level - 1]);
            print_set_envcolour(0xFF, 0xFF, 0x40, 0xFF);
        } else {
            sprintf(textBytes, "%s", sLevelNames[level - 1]);
            print_set_envcolour(0xFF, 0xFF, 0xFF, 0xFF);
        }
        print_small_text_light(SCREEN_WIDTH / 2, (SCREEN_HEIGHT / 2) - 40 + posY, textBytes,
                               PRINT_TEXT_ALIGN_CENTRE, PRINT_ALL, FONT_DEFAULT);
    }
}

#ifdef BETTER_REVERB

#define DEBUG_REVERB_PRESET_COUNT ARRAY_COUNT(gDebugBetterReverbSettings)

enum BetterReverbDebugFields {
    PPREVERB_USE_LIGHTWEIGHT,
    PPREVERB_DOWNSAMPLE_RATE,
    PPREVERB_IS_MONO,
    PPREVERB_FILTER_COUNT,
    PPREVERB_WINDOW_SIZE,
    PPREVERB_GAIN,
    PPREVERB_GAIN_INDEX,
    PPREVERB_REVERB_INDEX,
    PPREVERB_DELAYS_L,
    PPREVERB_DELAYS_R,
    PPREVERB_REVERB_MULTS_L,
    PPREVERB_REVERB_MULTS_R,
    PPREVERB_AREA_ECHO,
    PPREVERB_TOTAL,
};

struct BetterReverbDebugSizes {
    u8 treatAsEntryCount;
    u8 bytes;
    s32 entryMinimum;
    s32 entryMaximum;
};

static struct BetterReverbDebugSizes maxReverbEntrySizes[PPREVERB_TOTAL] = {
    { .treatAsEntryCount = TRUE,
      .bytes = 1,
      .entryMinimum = 0,
      .entryMaximum = 1 }, // useLightweightSettings
    { .treatAsEntryCount = TRUE,
      .bytes = 1,
      .entryMinimum = -1,
      .entryMaximum = 5 }, // downsampleRate (seems to work up to 7 before things are audibly dangerous,
                           // but I suspect it's still unsafe)
    { .treatAsEntryCount = TRUE, .bytes = 1, .entryMinimum = 0, .entryMaximum = 1 }, // isMono
    { .treatAsEntryCount = TRUE,
      .bytes = 1,
      .entryMinimum = 3,
      .entryMaximum = NUM_ALLPASS }, // filterCount
    { .treatAsEntryCount = FALSE,
      .bytes = 2,
      .entryMinimum = -1,
      .entryMaximum = 0x7FFF }, // windowSize
    { .treatAsEntryCount = FALSE, .bytes = 2, .entryMinimum = -1, .entryMaximum = 0x7FFF }, // gain
    { .treatAsEntryCount = FALSE, .bytes = 1, .entryMinimum = 0, .entryMaximum = 0xFF },    // gainIndex
    { .treatAsEntryCount = FALSE, .bytes = 1, .entryMinimum = 0, .entryMaximum = 0xFF }, // reverbIndex
    { .treatAsEntryCount = TRUE, .bytes = 1, .entryMinimum = 0, .entryMaximum = 1 },     // delaysL
    { .treatAsEntryCount = TRUE, .bytes = 1, .entryMinimum = 0, .entryMaximum = 1 },     // delaysR
    { .treatAsEntryCount = TRUE, .bytes = 1, .entryMinimum = 0, .entryMaximum = 1 },     // reverbMultsL
    { .treatAsEntryCount = TRUE, .bytes = 1, .entryMinimum = 0, .entryMaximum = 1 },     // reverbMultsR
    { .treatAsEntryCount = FALSE,
      .bytes = 1,
      .entryMinimum = -0x80,
      .entryMaximum = 0x7F }, // area echo (not part of struct)
};

#define REVERB_TOP_PRIO(x) (((x) | (0xFF << SOUNDARGS_SHIFT_PRIORITY)) & ~SOUND_NO_ECHO)
static u32 betterReverbSfx[] = {
    REVERB_TOP_PRIO(SOUND_MARIO_YAH_WAH_HOO),
    REVERB_TOP_PRIO(SOUND_MARIO_YAH_WAH_HOO + (1 << 16)),
    REVERB_TOP_PRIO(SOUND_MARIO_YAH_WAH_HOO + (2 << 16)),
    REVERB_TOP_PRIO(SOUND_MARIO_HOOHOO),
    REVERB_TOP_PRIO(SOUND_MARIO_YAHOO),
    REVERB_TOP_PRIO(SOUND_MARIO_UH),
    REVERB_TOP_PRIO(SOUND_MARIO_HRMM),
    REVERB_TOP_PRIO(SOUND_MARIO_WAH2),
    REVERB_TOP_PRIO(SOUND_MARIO_WHOA),
    REVERB_TOP_PRIO(SOUND_MARIO_EEUH),
    REVERB_TOP_PRIO(SOUND_MARIO_ATTACKED),
    REVERB_TOP_PRIO(SOUND_MARIO_OOOF),
    REVERB_TOP_PRIO(SOUND_MARIO_HERE_WE_GO),
    REVERB_TOP_PRIO(SOUND_MARIO_YAWNING),
    REVERB_TOP_PRIO(SOUND_MARIO_WAAAOOOW),
    REVERB_TOP_PRIO(SOUND_MARIO_HAHA),
    REVERB_TOP_PRIO(SOUND_MARIO_UH_LEDGE_CLIMB_FAST),
    REVERB_TOP_PRIO(SOUND_MARIO_ON_FIRE),
    REVERB_TOP_PRIO(SOUND_MARIO_DYING),
    REVERB_TOP_PRIO(SOUND_MARIO_PANTING_COLD),
    REVERB_TOP_PRIO(SOUND_MARIO_PANTING),
    REVERB_TOP_PRIO(SOUND_MARIO_MAMA_MIA),
    REVERB_TOP_PRIO(SOUND_MARIO_DROWNING),
    REVERB_TOP_PRIO(SOUND_MARIO_YAHOO_WAHA_YIPPEE),
    REVERB_TOP_PRIO(SOUND_MARIO_YAHOO_WAHA_YIPPEE + (3 << 16)),
    REVERB_TOP_PRIO(SOUND_MARIO_YAHOO_WAHA_YIPPEE + (4 << 16)),
    REVERB_TOP_PRIO(SOUND_MARIO_DOH),
    REVERB_TOP_PRIO(SOUND_MARIO_GAME_OVER),
    REVERB_TOP_PRIO(SOUND_MARIO_HELLO),
    REVERB_TOP_PRIO(SOUND_MARIO_PRESS_START_TO_PLAY),
    REVERB_TOP_PRIO(SOUND_MARIO_TWIRL_BOUNCE),
    REVERB_TOP_PRIO(SOUND_MARIO_SO_LONGA_BOWSER),
    REVERB_TOP_PRIO(SOUND_MARIO_IMA_TIRED),
};
#undef REVERB_TOP_PRIO

static s8 ppAreaEchos[DEBUG_REVERB_PRESET_COUNT] = { 0 };

static s32 ppReverbSide = 0;
static s32 ppReverbSelectY = 0;

s32 better_reverb_get_or_set_field(u8 shouldSet, s32 xIndex, s32 yIndex, s32 valueToSet) {
    s32 ret = 0;

    if (shouldSet) {
        if (valueToSet < maxReverbEntrySizes[yIndex].entryMinimum) {
            valueToSet = maxReverbEntrySizes[yIndex].entryMinimum;
        } else if (valueToSet > maxReverbEntrySizes[yIndex].entryMaximum) {
            valueToSet = maxReverbEntrySizes[yIndex].entryMaximum;
        }

        switch (yIndex) {
            case PPREVERB_USE_LIGHTWEIGHT:
                gDebugBetterReverbSettings[xIndex].useLightweightSettings = valueToSet;
                break;
            case PPREVERB_DOWNSAMPLE_RATE:
                gDebugBetterReverbSettings[xIndex].downsampleRate = valueToSet;
                break;
            case PPREVERB_IS_MONO:
                gDebugBetterReverbSettings[xIndex].isMono = valueToSet;
                break;
            case PPREVERB_FILTER_COUNT:
                gDebugBetterReverbSettings[xIndex].filterCount = valueToSet;
                break;
            case PPREVERB_WINDOW_SIZE:
                gDebugBetterReverbSettings[xIndex].windowSize = valueToSet;
                break;
            case PPREVERB_GAIN:
                gDebugBetterReverbSettings[xIndex].gain = valueToSet;
                break;
            case PPREVERB_GAIN_INDEX:
                gDebugBetterReverbSettings[xIndex].gainIndex = valueToSet;
                break;
            case PPREVERB_REVERB_INDEX:
                gDebugBetterReverbSettings[xIndex].reverbIndex = valueToSet;
                break;
            case PPREVERB_DELAYS_L:
                gDebugBetterReverbSettings[xIndex].delaysL = sReverbDelaysArr[valueToSet];
                break;
            case PPREVERB_DELAYS_R:
                gDebugBetterReverbSettings[xIndex].delaysR = sReverbDelaysArr[valueToSet];
                break;
            case PPREVERB_REVERB_MULTS_L:
                gDebugBetterReverbSettings[xIndex].reverbMultsL = sReverbMultsArr[valueToSet];
                break;
            case PPREVERB_REVERB_MULTS_R:
                gDebugBetterReverbSettings[xIndex].reverbMultsR = sReverbMultsArr[valueToSet];
                break;
            case PPREVERB_AREA_ECHO:
                if (gCurrentArea != NULL && !gCurrentArea->useEchoOverride) {
                    u8 level = gCurrLevelNum;
                    u8 area = gCurrAreaIndex - 1;
                    if (level > LEVEL_MAX) {
                        level = LEVEL_MAX;
                    }
                    if (area > 2) {
                        area = 2;
                    }

                    gCurrentArea->echoOverride = sLevelAreaReverbs[level][area];
                    gCurrentArea->useEchoOverride = TRUE;

                    for (u32 i = 0; i < DEBUG_REVERB_PRESET_COUNT; i++) {
                        ppAreaEchos[i] = gCurrentArea->echoOverride;
                    }
                }
                ppAreaEchos[xIndex] = valueToSet;
                break;

                ret = valueToSet;
        }
    } else {
        switch (yIndex) {
            case PPREVERB_USE_LIGHTWEIGHT:
                ret = gDebugBetterReverbSettings[xIndex].useLightweightSettings;
                break;
            case PPREVERB_DOWNSAMPLE_RATE:
                ret = gDebugBetterReverbSettings[xIndex].downsampleRate;
                break;
            case PPREVERB_IS_MONO:
                ret = gDebugBetterReverbSettings[xIndex].isMono;
                break;
            case PPREVERB_FILTER_COUNT:
                ret = gDebugBetterReverbSettings[xIndex].filterCount;
                break;
            case PPREVERB_WINDOW_SIZE:
                ret = gDebugBetterReverbSettings[xIndex].windowSize;
                break;
            case PPREVERB_GAIN:
                ret = gDebugBetterReverbSettings[xIndex].gain;
                break;
            case PPREVERB_GAIN_INDEX:
                ret = gDebugBetterReverbSettings[xIndex].gainIndex;
                break;
            case PPREVERB_REVERB_INDEX:
                ret = gDebugBetterReverbSettings[xIndex].reverbIndex;
                break;
            case PPREVERB_DELAYS_L:
                ret = (u32) ((u8 *) gDebugBetterReverbSettings[xIndex].delaysL
                             - (u8 *) &sReverbDelaysArr[0][0])
                      / sizeof(sReverbDelaysArr[0]);
                break;
            case PPREVERB_DELAYS_R:
                ret = (u32) ((u8 *) gDebugBetterReverbSettings[xIndex].delaysR
                             - (u8 *) &sReverbDelaysArr[0][0])
                      / sizeof(sReverbDelaysArr[0]);
                break;
            case PPREVERB_REVERB_MULTS_L:
                ret = (u32) ((u8 *) gDebugBetterReverbSettings[xIndex].reverbMultsL
                             - (u8 *) &sReverbMultsArr[0][0])
                      / sizeof(sReverbMultsArr[0]);
                break;
            case PPREVERB_REVERB_MULTS_R:
                ret = (u32) ((u8 *) gDebugBetterReverbSettings[xIndex].reverbMultsR
                             - (u8 *) &sReverbMultsArr[0][0])
                      / sizeof(sReverbMultsArr[0]);
                break;
            case PPREVERB_AREA_ECHO:
                if (gCurrentArea != NULL && !gCurrentArea->useEchoOverride) {
                    u8 level = gCurrLevelNum;
                    u8 area = gCurrAreaIndex - 1;
                    if (level > LEVEL_MAX) {
                        level = LEVEL_MAX;
                    }
                    if (area > 2) {
                        area = 2;
                    }

                    gCurrentArea->echoOverride = sLevelAreaReverbs[level][area];
                    gCurrentArea->useEchoOverride = TRUE;

                    for (u32 i = 0; i < DEBUG_REVERB_PRESET_COUNT; i++) {
                        ppAreaEchos[i] = gCurrentArea->echoOverride;
                    }
                }
                ret = ppAreaEchos[xIndex];
                break;
        }

        if (ret < maxReverbEntrySizes[yIndex].entryMinimum) {
            ret = maxReverbEntrySizes[yIndex].entryMinimum;
        } else if (ret > maxReverbEntrySizes[yIndex].entryMaximum) {
            ret = maxReverbEntrySizes[yIndex].entryMaximum;
        }
    }

    return ret;
}

void better_reverb_preset_menu(void) {
    char textBytes[16];
    s32 printValue;
    s32 x;
    s32 y;

    prepare_blank_box();
    render_blank_box_rounded(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0, 0, 0, 127);
    finish_blank_box();

    print_set_envcolour(63, 159, 127, 255),
        print_small_text(
            SCREEN_WIDTH / 2, SCREEN_HEIGHT - 48,
            "<COL_3FFF9FFF>D-Pad Up/Down:<COL_--------> Scroll, <COL_3FFF9FFF>Start:<COL_--------> Switch Preset A/B",
            PRINT_TEXT_ALIGN_CENTRE, PRINT_ALL, FONT_OUTLINE);
    print_set_envcolour(63, 159, 127, 255),
        print_small_text(
            SCREEN_WIDTH / 2, SCREEN_HEIGHT - 36,
            "<COL_3FFF9FFF>D-Pad L/R:<COL_--------> Fine Adjustment, <COL_3FFF9FFF>Z/R:<COL_--------> Coarse Adjustment",
            PRINT_TEXT_ALIGN_CENTRE, PRINT_ALL, FONT_OUTLINE);
    print_set_envcolour(63, 159, 127, 255),
        print_small_text(
            SCREEN_WIDTH / 2, SCREEN_HEIGHT - 24,
            "<COL_3FFF9FFF>A:<COL_--------> Apply Selected Preset, <COL_3FFF9FFF>B:<COL_--------> Preview SFX",
            PRINT_TEXT_ALIGN_CENTRE, PRINT_ALL, FONT_OUTLINE);

    x = 32;
    y = 16;
    for (s32 j = 0; j < PPREVERB_TOTAL; j++) {
        y += 12;
        if (j == ppReverbSelectY) {
            print_set_envcolour(255, 255, 159, 255);
        } else {
            print_set_envcolour(191, 159, 191, 255);
        }
        switch (j) {
            case PPREVERB_USE_LIGHTWEIGHT:
                print_small_text_light(x, y, "Lightweight:", PRINT_TEXT_ALIGN_LEFT, PRINT_ALL,
                                       FONT_OUTLINE);
                break;
            case PPREVERB_DOWNSAMPLE_RATE:
                print_small_text_light(x, y, "Downsample Rate:", PRINT_TEXT_ALIGN_LEFT, PRINT_ALL,
                                       FONT_OUTLINE);
                break;
            case PPREVERB_IS_MONO:
                print_small_text_light(x, y, "Mono:", PRINT_TEXT_ALIGN_LEFT, PRINT_ALL, FONT_OUTLINE);
                break;
            case PPREVERB_FILTER_COUNT:
                print_small_text_light(x, y, "Filter Count:", PRINT_TEXT_ALIGN_LEFT, PRINT_ALL,
                                       FONT_OUTLINE);
                break;
            case PPREVERB_WINDOW_SIZE:
                print_small_text_light(x, y, "Window Size:", PRINT_TEXT_ALIGN_LEFT, PRINT_ALL,
                                       FONT_OUTLINE);
                break;
            case PPREVERB_GAIN:
                print_small_text_light(x, y, "Gain:", PRINT_TEXT_ALIGN_LEFT, PRINT_ALL, FONT_OUTLINE);
                break;
            case PPREVERB_GAIN_INDEX:
                print_small_text_light(x, y, "Gain Index:", PRINT_TEXT_ALIGN_LEFT, PRINT_ALL,
                                       FONT_OUTLINE);
                break;
            case PPREVERB_REVERB_INDEX:
                print_small_text_light(x, y, "Reverb Index:", PRINT_TEXT_ALIGN_LEFT, PRINT_ALL,
                                       FONT_OUTLINE);
                break;
            case PPREVERB_DELAYS_L:
                print_small_text_light(x, y, "Delays L:", PRINT_TEXT_ALIGN_LEFT, PRINT_ALL,
                                       FONT_OUTLINE);
                break;
            case PPREVERB_DELAYS_R:
                print_small_text_light(x, y, "Delays R:", PRINT_TEXT_ALIGN_LEFT, PRINT_ALL,
                                       FONT_OUTLINE);
                break;
            case PPREVERB_REVERB_MULTS_L:
                print_small_text_light(x, y, "Reverb Mults L:", PRINT_TEXT_ALIGN_LEFT, PRINT_ALL,
                                       FONT_OUTLINE);
                break;
            case PPREVERB_REVERB_MULTS_R:
                print_small_text_light(x, y, "Reverb Mults R:", PRINT_TEXT_ALIGN_LEFT, PRINT_ALL,
                                       FONT_OUTLINE);
                break;
            case PPREVERB_AREA_ECHO:
                print_small_text_light(x, y, "Area Echo:", PRINT_TEXT_ALIGN_LEFT, PRINT_ALL,
                                       FONT_OUTLINE);
                break;
        }
    }

    for (s32 i = 0; i < DEBUG_REVERB_PRESET_COUNT; i++) {
        s32 windowSize = better_reverb_get_or_set_field(FALSE, i, PPREVERB_WINDOW_SIZE, 0);
        s32 downsampleRate = better_reverb_get_or_set_field(FALSE, i, PPREVERB_DOWNSAMPLE_RATE, 0);
        s32 isLightweight = better_reverb_get_or_set_field(FALSE, i, PPREVERB_USE_LIGHTWEIGHT, 0);
        x = (SCREEN_WIDTH / 2) + (i * 84);
        y = 12;
        if (i == ppReverbSide) {
            print_set_envcolour(255, 255, 159, 255);
        } else {
            print_set_envcolour(191, 159, 191, 255);
        }
        sprintf(textBytes, "PRESET %c", 'A' + i);
        print_small_text_light(x, y, textBytes, PRINT_TEXT_ALIGN_LEFT, PRINT_ALL, FONT_OUTLINE);
        y += 4;
        for (s32 j = 0; j < PPREVERB_TOTAL; j++) {
            y += 12;
            printValue = better_reverb_get_or_set_field(FALSE, i, j, 0);
            if (i == ppReverbSide && j == ppReverbSelectY) {
                print_set_envcolour(255, 159, 0, 255);
            } else if (windowSize == 0) { // All reverb disabled
                if (j == PPREVERB_WINDOW_SIZE) {
                    print_set_envcolour(255, 255, 255, 255);
                } else {
                    print_set_envcolour(95, 95, 95, 255);
                }
            } else if (downsampleRate <= 0) { // Vanilla reverb
                switch (j) {
                    case PPREVERB_DOWNSAMPLE_RATE:
                    case PPREVERB_WINDOW_SIZE:
                    case PPREVERB_GAIN:
                    case PPREVERB_AREA_ECHO:
                        print_set_envcolour(255, 255, 255, 255);
                        break;
                    default:
                        print_set_envcolour(95, 95, 95, 255);
                        break;
                }
            } else if (isLightweight) { // Lightweight reverb
                switch (j) {
                    case PPREVERB_FILTER_COUNT:
                    case PPREVERB_GAIN_INDEX:
                    case PPREVERB_REVERB_INDEX:
                    case PPREVERB_REVERB_MULTS_L:
                    case PPREVERB_REVERB_MULTS_R:
                        print_set_envcolour(95, 95, 95, 255);
                        break;
                    default:
                        print_set_envcolour(255, 255, 255, 255);
                        break;
                }
            } else { // Standard reverb
                print_set_envcolour(255, 255, 255, 255);
            }

            if (maxReverbEntrySizes[j].bytes == 2) {
                sprintf(textBytes, "0x%04X", (u16) printValue);
            } else if (!maxReverbEntrySizes[j].treatAsEntryCount) {
                sprintf(textBytes, "0x%02X", (u8) printValue);
            } else if (j == PPREVERB_USE_LIGHTWEIGHT || j == PPREVERB_IS_MONO) {
                if (printValue == 0) {
                    sprintf(textBytes, "FALSE");
                } else {
                    sprintf(textBytes, "TRUE");
                }
            } else {
                sprintf(textBytes, "%d", printValue);
            }

            print_small_text_light(x, y, textBytes, PRINT_TEXT_ALIGN_LEFT, PRINT_ALL, FONT_OUTLINE);
        }
    }
}
#endif

u8 gLastWarpID = 0;

// Most velocity values can be rounded to one decimal place without invoking
// the general formatter. Keep printf for exceptional magnitudes and values
// close to a half-tenth, where binary rounding can affect the displayed digit.
static void format_general_velocity(char *out, f32 value) {
    union {
        f32 f;
        u32 bits;
    } representation = { value };
    f32 magnitude = value < 0.0f ? -value : value;
    if (!(magnitude < 9999.0f)) {
        sprintf(out, "%1.1f", value);
        return;
    }

    // _Ldtob prints zero when no significant digit reaches the tenths place.
    f32 tenths = magnitude < 0.1f ? 0.0f : magnitude * 10.0f;
    f32 fraction = tenths - (s32) tenths;
    if (fraction > 0.48f && fraction < 0.52f) {
        sprintf(out, "%1.1f", value);
        return;
    }

    s32 rounded = (s32) (tenths + 0.5f);
    if (representation.bits >> 31) {
        *out++ = '-';
    }
    // At most four whole digits remain. Emit them in display order.
    s32 whole = rounded / 10;
    if (whole >= 1000) {
        *out++ = '0' + whole / 1000;
    }
    if (whole >= 100) {
        *out++ = '0' + whole / 100 % 10;
    }
    if (whole >= 10) {
        *out++ = '0' + whole / 10 % 10;
    }
    *out++ = '0' + whole % 10;
    *out++ = '.';
    *out++ = '0' + rounded % 10;
    *out = '\0';
}

void puppyprint_render_general_vars(void) {

    char textBytes[200];
    u32 floorType = 0;
    u32 objParams = 0;
    if (gMarioState->floor) {
        floorType = gMarioState->floor->type;
    }
    if (gMarioState->interactObj) {
        objParams = gMarioState->interactObj->oBehParams;
    }

    sprintf(
        textBytes,
        "World\n\nObjects: %d/%d\n\nLevel ID: %d\nCourse ID: %d\nArea ID: %d\nRoom ID: %d\n\nInteract:   \n0x%08X\nWarp: 0x%02X",
        gObjectCounter, OBJECT_POOL_CAPACITY, gCurrLevelNum, gCurrCourseNum, gCurrAreaIndex,
        gMarioCurrentRoom, objParams, gLastWarpID);
    print_small_text_light(SCREEN_WIDTH - 16, 36, textBytes, PRINT_TEXT_ALIGN_RIGHT, PRINT_ALL,
                           FONT_OUTLINE);

#ifndef ENABLE_CREDITS_BENCHMARK
    if (gMarioObject) {
        char forwardVelocity[48], verticalVelocity[48];
        format_general_velocity(forwardVelocity, gMarioState->forwardVel);
        format_general_velocity(verticalVelocity, gMarioState->vel[1]);
        sprintf(
            textBytes,
            "Mario\n\nX: %d\nY: %d\nZ: %d\nYaw: 0x%04X\n\nfVel: %s\nyVel: %s\n\nHealth: %03X\nAction: 0x%02X\nFloor Type: 0x%02X\nWater Height: %d",
            (s32) (gMarioState->pos[0]), (s32) (gMarioState->pos[1]), (s32) (gMarioState->pos[2]),
            (u16) (gMarioState->faceAngle[1]), forwardVelocity, verticalVelocity,
            (s32) (gMarioState->health), (u32) (gMarioState->action & ACT_ID_MASK), (u32) (floorType),
            (s32) (gMarioState->waterLevel));
        print_small_text_light(16, 36, textBytes, PRINT_TEXT_ALIGN_LEFT, PRINT_ALL, FONT_OUTLINE);
        // Commands grow from the front and display-list allocations grow from the back.
        s32 freeCommands = (gGfxPoolEnd - (u8 *) gDisplayListHead) / (s32) sizeof(Gfx);
        sprintf(textBytes, "Gfx Pool: %d / %d", GFX_POOL_SIZE - freeCommands, GFX_POOL_SIZE);
        print_small_text_light(SCREEN_WIDTH / 2, SCREEN_HEIGHT - 16, textBytes, PRINT_TEXT_ALIGN_CENTRE,
                               PRINT_ALL, FONT_OUTLINE);
    }
#endif
}

void puppyprint_render_walk_speed(void) {
    char textBytes[128];
    f32 forwardSpeed = gMarioObject != NULL ? gMarioState->forwardVel : 0.0f;

    sprintf(textBytes,
            "Walking speed trial\n\nTarget: %d\nForward speed: %1.1f\n\nD-Pad Left/Right: switch",
            gDebugFastWalk ? (s32) WALK_DEBUG_TARGET_SPEED
                           : (s32) mario_character_movement()->walkTarget,
            forwardSpeed);
    print_small_text_light(16, 36, textBytes, PRINT_TEXT_ALIGN_LEFT, PRINT_ALL, FONT_OUTLINE);
}

static void puppyprint_render_character(void) {
    char textBytes[320];
    sprintf(textBytes,
            "Character\n\nActive: %s\nMovement: %s\n\nD-Pad Left/Right: appearance\nApplies "
            "immediately\nFast-walk override: %s",
            mario_character_name(mario_character_active_index()), mario_character_movement_name(),
            gDebugFastWalk ? "ON" : "OFF");
    print_small_text_light(16, 36, textBytes, PRINT_TEXT_ALIGN_LEFT, PRINT_ALL, FONT_OUTLINE);
}

struct PuppyPrintPage ppPages[] = {
#ifdef USE_PROFILER
    [PUPPYPRINT_PAGE_PROFILER] = { &puppyprint_render_standard, "Profiler" },
#endif
    [PUPPYPRINT_PAGE_GENERAL] = { &puppyprint_render_general_vars, "General" },
    [PUPPYPRINT_PAGE_COLLISION] = { &puppyprint_render_collision, "Collision" },
#ifdef USE_PROFILER
    [PUPPYPRINT_PAGE_MINIMAL] = { &puppyprint_render_minimal, "Minimal" },
#endif
    [PUPPYPRINT_PAGE_CHARACTER] = { &puppyprint_render_character, "Character" },
    [PUPPYPRINT_PAGE_WALK_SPEED] = { &puppyprint_render_walk_speed, "Walking" },
    [PUPPYPRINT_PAGE_AUDIO] = { &print_audio_overview, "Audio" },
    [PUPPYPRINT_PAGE_RAM] = { &print_ram_overview, "Segments" },
    [PUPPYPRINT_PAGE_LOG] = { &print_console_log, "Log" },
    [PUPPYPRINT_PAGE_LEVEL_SELECT] = { &puppyprint_level_select_menu, "Level Select" },
#ifdef BETTER_REVERB
    [PUPPYPRINT_PAGE_BETTER_REVERB] = { &better_reverb_preset_menu, "Reverb Config" },
#endif
};

#define MENU_BOX_WIDTH 128
#define MAX_DEBUG_OPTIONS (sizeof(ppPages) / sizeof(struct PuppyPrintPage))

void render_page_menu(void) {
    s32 i;
    s32 posY;
    s32 scrollY = (36 / (MAX_DEBUG_OPTIONS - 1));

    prepare_blank_box();
    render_blank_box_rounded(32, 32, (32 + MENU_BOX_WIDTH), (32 + 72), 0x00, 0x00, 0x00, 0xC0);
    render_blank_box_rounded(((32 + MENU_BOX_WIDTH) - 8), (32 + (scrollY * sDebugOption)),
                             (32 + MENU_BOX_WIDTH), (32 + (scrollY * sDebugOption) + 36), 0xFF, 0xFF,
                             0xFF, 0xFF);
    finish_blank_box();

    for (i = 0; i < (s32) MAX_DEBUG_OPTIONS; i++) {
        s32 yOffset = ((sDebugOption > 5) ? (sDebugOption - 5) : 0);
        posY = (38 + ((i - yOffset) * 10));
        if ((posY > 32) && (posY < 90)) {
            if (sDebugOption == i) {
                print_set_envcolour(0xFF, 0x40, 0x40, 0xFF);
            } else {
                print_set_envcolour(0xFF, 0xFF, 0xFF, 0xFF);
            }

            print_small_text_light((28 + (MENU_BOX_WIDTH / 2)), posY, ppPages[i].name,
                                   PRINT_TEXT_ALIGN_CENTRE, PRINT_ALL, FONT_DEFAULT);
        }
    }
}

void puppyprint_debug_update(void) {
    if (game_options_debug_active()) {
        return;
    }
#ifdef ENABLE_CREDITS_BENCHMARK
    // Private profiling builds retain their read-only General display.
    fDebug = TRUE;
#else
    fDebug = FALSE;
#endif
    sDebugMenu = FALSE;
    sPPDebugPage = sDebugOption = PUPPYPRINT_PAGE_GENERAL;
    logViewer = FALSE;
    gDebugFastWalk = FALSE;
    gPuppyWarp = gPuppyWarpArea = 0;
    sDebugHeldDpad = sDebugManualDirections = 0;
    sDebugRepeatTimer = DEBUG_DPAD_REPEAT_DELAY_FRAMES;
#ifdef VISUAL_DEBUG
    viewCycle = hitboxView = surfaceView = 0;
#endif
}

void puppyprint_render_profiler(void) {
    puppyprint_debug_update();
    PUPPYPRINT_GET_SNAPSHOT();

    bzero(&gCurrEnvCol, sizeof(ColorRGBA));
    print_set_envcolour(255, 255, 255, 255);

    if (!fDebug) {
        profiler_update(PROFILER_TIME_PUPPYPRINT1, osGetCount() - first);
        return;
    }
    if (ppPages[sPPDebugPage].func != NULL) {
        (ppPages[sPPDebugPage].func)();
    }

    if (sDebugMenu) {
        render_page_menu();
    }
    profiler_update(PROFILER_TIME_PUPPYPRINT1, osGetCount() - first);
}

void puppyprint_profiler_process(void) {
    puppyprint_debug_update();
    PUPPYPRINT_GET_SNAPSHOT();
    if (!game_options_debug_active()) {
        profiler_update(PROFILER_TIME_PUPPYPRINT2, osGetCount() - first);
        return;
    }
    s32 menuWasOpen = sDebugMenu;

    if (fDebug && (gPlayer1Controller->buttonPressed & L_TRIG)
        && (sDebugMenu || puppyprint_pauses_gameplay()
            || (gPlayer1Controller->stickMag == 0.0f
                // A level-select arrival can leave Mario swimming or airborne indefinitely.
                && (sDebugOption == PUPPYPRINT_PAGE_LEVEL_SELECT
                    || !(gMarioState->action & (ACT_FLAG_AIR | ACT_FLAG_SWIMMING)))))) {
        sDebugMenu ^= TRUE;
        if (sDebugMenu == FALSE) {
            sPPDebugPage = sDebugOption;
        }
    }

    if ((gPlayer1Controller->buttonPressed & (L_TRIG | U_JPAD))
        && (gPlayer1Controller->buttonDown & L_TRIG) && (gPlayer1Controller->buttonDown & U_JPAD)) {
        fDebug ^= TRUE;
        sDebugMenu = FALSE;
        if (!fDebug) {
            sPPDebugPage = PUPPYPRINT_PAGE_GENERAL;
        }
    }

    if (!fDebug || sDebugMenu != menuWasOpen) {
        sDebugHeldDpad = 0;
        sDebugManualDirections = 0;
        sDebugRepeatTimer = DEBUG_DPAD_REPEAT_DELAY_FRAMES;
    }

    if (!fDebug) {
        profiler_update(PROFILER_TIME_PUPPYPRINT2, osGetCount() - first);
        return;
    }
    u16 buttons = gPlayer1Controller->buttonPressed;
    if (sDebugMenu || !menuWasOpen) {
        buttons = puppyprint_debug_dpad_buttons(buttons, gPlayer1Controller->buttonDown);
    }

    if (sDebugMenu) {
        sDebugOption =
            puppyprint_debug_move(sDebugOption, ARRAY_COUNT(ppPages), buttons, U_JPAD, D_JPAD);
    } else {
        if (fDebug && !menuWasOpen && sPPDebugPage == PUPPYPRINT_PAGE_CHARACTER
            && !(gPlayer1Controller->buttonPressed & L_TRIG)) {
            u16 direction = buttons & (L_JPAD | R_JPAD);
            s32 index = mario_character_requested_index();
            if (direction == L_JPAD || direction == R_JPAD) {
                do {
                    index = (index + (direction == R_JPAD ? 1 : MARIO_CHARACTER_COUNT - 1))
                            % MARIO_CHARACTER_COUNT;
                } while (!mario_character_request(index));
                mario_character_apply_appearance(gCurrDemoInput != NULL || gCurrCreditsEntry != NULL);
            }
        }
        if (fDebug && sPPDebugPage == PUPPYPRINT_PAGE_WALK_SPEED
            && (gPlayer1Controller->buttonPressed & (L_JPAD | R_JPAD))) {
            gDebugFastWalk ^= TRUE;
        }
        if (fDebug && !menuWasOpen && sPPDebugPage == PUPPYPRINT_PAGE_LEVEL_SELECT) {
            puppyprint_update_level_select(buttons);
        } else {
            sLevelSelectOption = level_select_index(gCurrLevelNum);
            sLevelSelectOptionWarp %= level_select_warp_count(gCurrLevelNum);
        }
        // Collision toggles.
        if (fDebug && sPPDebugPage == PUPPYPRINT_PAGE_COLLISION) {
            if (gPlayer1Controller->buttonPressed & Z_TRIG) {
                collision_mesh_benchmark_run();
            } else if (gPlayer1Controller->buttonPressed & B_BUTTON) {
                collision_mesh_benchmark_reset();
            }
        }
#ifdef VISUAL_DEBUG
        if (sPPDebugPage == PUPPYPRINT_PAGE_COLLISION) {
            if (buttons & R_JPAD) {
                viewCycle++;
            }
            if (buttons & L_JPAD) {
                viewCycle--;
            }
            if (viewCycle == 4) {
                viewCycle = 0;
            }
            if (viewCycle == 255) {
                viewCycle = 3;
            }
        }
#endif
        if (sPPDebugPage == PUPPYPRINT_PAGE_RAM) {
            if (buttons & U_JPAD && gPPSegScroll > 0) {
                gPPSegScroll = MAX((s32) gPPSegScroll - 3, 0);
            } else if (buttons & D_JPAD && gPPSegScroll < (12 * 32)) {
                gPPSegScroll = MIN((s32) gPPSegScroll + 3, 12 * 32);
            }
        }
#ifdef BETTER_REVERB
        if (sPPDebugPage == PUPPYPRINT_PAGE_BETTER_REVERB) {
            s32 grabbedValue = better_reverb_get_or_set_field(FALSE, ppReverbSide, ppReverbSelectY, 0);

            // These only need to be done once, but not really worth optimizing tbh
            maxReverbEntrySizes[PPREVERB_DELAYS_L].entryMaximum = gReverbDelaysArrCount - 1;
            maxReverbEntrySizes[PPREVERB_DELAYS_R].entryMaximum = gReverbDelaysArrCount - 1;
            maxReverbEntrySizes[PPREVERB_REVERB_MULTS_L].entryMaximum = gReverbMultsArrCount - 1;
            maxReverbEntrySizes[PPREVERB_REVERB_MULTS_R].entryMaximum = gReverbMultsArrCount - 1;

            if (gPlayer1Controller->buttonPressed & (A_BUTTON | B_BUTTON)) {
                u8 betterReverbLastPreset = gBetterReverbPresetValue;

                if (gCurrentArea != NULL) {
                    gCurrentArea->useEchoOverride = TRUE;
                    gBetterReverbPresetValue = (u8) (s8) (ppReverbSide - DEBUG_REVERB_PRESET_COUNT);
                    gCurrentArea->echoOverride = ppAreaEchos[ppReverbSide];
                }

                if (sAudioIsInitialized) {
                    if (gAudioLoadLock != AUDIO_LOCK_UNINITIALIZED) {
                        gAudioLoadLock = AUDIO_LOCK_LOADING;

                        init_reverb_us(0);

                        if (gAudioLoadLock != AUDIO_LOCK_UNINITIALIZED) {
                            gAudioLoadLock = AUDIO_LOCK_NOT_LOADING;
                        }
                    }
                }

                gBetterReverbPresetValue = betterReverbLastPreset;

                if (gPlayer1Controller->buttonPressed & B_BUTTON) {
                    u32 sound = rng_bounded(RNG_COSMETIC, ARRAY_COUNT(betterReverbSfx));
                    play_sound(betterReverbSfx[sound], gGlobalSoundSource);
                } else { // A_BUTTON
                    sPPDebugPage = 0;
                }
            } else if (buttons & L_JPAD) {
                if (ppReverbSelectY == PPREVERB_FILTER_COUNT) {
                    grabbedValue -= 3;
                } else if ((ppReverbSelectY == PPREVERB_WINDOW_SIZE || ppReverbSelectY == PPREVERB_GAIN)
                           && grabbedValue > 0 && grabbedValue <= 0x80) {
                    grabbedValue = 0;
                } else {
                    if (maxReverbEntrySizes[ppReverbSelectY].bytes == 2) {
                        grabbedValue -= 0x80;
                    } else {
                        grabbedValue -= 0x1;
                    }
                }

                better_reverb_get_or_set_field(TRUE, ppReverbSide, ppReverbSelectY, grabbedValue);
            } else if (buttons & R_JPAD) {
                if (ppReverbSelectY == PPREVERB_FILTER_COUNT) {
                    grabbedValue += 3;
                } else if ((ppReverbSelectY == PPREVERB_WINDOW_SIZE || ppReverbSelectY == PPREVERB_GAIN)
                           && grabbedValue < 0) {
                    grabbedValue = 0;
                } else {
                    if (maxReverbEntrySizes[ppReverbSelectY].bytes == 2) {
                        grabbedValue += 0x80;
                    } else {
                        grabbedValue += 0x1;
                    }
                }

                better_reverb_get_or_set_field(TRUE, ppReverbSide, ppReverbSelectY, grabbedValue);
            } else if (gPlayer1Controller->buttonPressed & Z_TRIG) {
                if (ppReverbSelectY == PPREVERB_FILTER_COUNT) {
                    grabbedValue -= 3;
                } else if ((ppReverbSelectY == PPREVERB_WINDOW_SIZE || ppReverbSelectY == PPREVERB_GAIN)
                           && grabbedValue > 0 && grabbedValue <= 0x800) {
                    grabbedValue = 0;
                } else {
                    if (maxReverbEntrySizes[ppReverbSelectY].bytes == 2) {
                        grabbedValue -= 0x800;
                    } else if (!maxReverbEntrySizes[ppReverbSelectY].treatAsEntryCount) {
                        grabbedValue -= 0x10;
                    } else {
                        grabbedValue -= 0x1;
                    }
                }

                better_reverb_get_or_set_field(TRUE, ppReverbSide, ppReverbSelectY, grabbedValue);
            } else if (gPlayer1Controller->buttonPressed & R_TRIG) {
                if (ppReverbSelectY == PPREVERB_FILTER_COUNT) {
                    grabbedValue += 3;
                } else if ((ppReverbSelectY == PPREVERB_WINDOW_SIZE || ppReverbSelectY == PPREVERB_GAIN)
                           && grabbedValue < 0) {
                    grabbedValue = 0;
                } else {
                    if (maxReverbEntrySizes[ppReverbSelectY].bytes == 2) {
                        grabbedValue += 0x800;
                    } else if (!maxReverbEntrySizes[ppReverbSelectY].treatAsEntryCount) {
                        grabbedValue += 0x10;
                    } else {
                        grabbedValue += 0x1;
                    }
                }

                better_reverb_get_or_set_field(TRUE, ppReverbSide, ppReverbSelectY, grabbedValue);
            } else if (buttons & D_JPAD) {
                ppReverbSelectY = (ppReverbSelectY + 1) % PPREVERB_TOTAL;
            } else if (buttons & U_JPAD) {
                ppReverbSelectY = (ppReverbSelectY + PPREVERB_TOTAL - 1) % PPREVERB_TOTAL;
            } else if (gPlayer1Controller->buttonPressed & START_BUTTON) {
                ppReverbSide = (ppReverbSide + 1) % DEBUG_REVERB_PRESET_COUNT;
            }
        }
#endif
    }
    profiler_update(PROFILER_TIME_PUPPYPRINT2, osGetCount() - first);
}
#endif

s32 print_set_envcolour(u8 r, u8 g, u8 b, u8 a) {
    if ((r != gCurrEnvCol[0]) || (g != gCurrEnvCol[1]) || (b != gCurrEnvCol[2])
        || (a != gCurrEnvCol[3])) {
        gDPSetEnvColor(gDisplayListHead++, (Color) r, (Color) g, (Color) b, (Color) a);
        vec4_set(gCurrEnvCol, r, g, b, a);

        return TRUE;
    }

    return FALSE;
}

#define BLANK 0, 0, 0, ENVIRONMENT, 0, 0, 0, ENVIRONMENT

void prepare_blank_box(void) {
    gDPSetCombineMode(gDisplayListHead++, BLANK, BLANK);
}

void finish_blank_box(void) {
    gDPPipeSync(gDisplayListHead++);
    print_set_envcolour(255, 255, 255, 255);
    gSPDisplayList(gDisplayListHead++, dl_hud_img_end);
}

// This does some epic shenanigans to figure out the optimal way to draw this.
// If the width is a multiple of 4, then use fillmode (fastest)
// Otherwise, if there's transparency, it uses that rendermode, which is slower than using opaque
// rendermodes.
void render_blank_box(s32 x1, s32 y1, s32 x2, s32 y2, u8 r, u8 g, u8 b, u8 a) {
    if (x2 < x1) {
        u32 temp = x2;
        x2 = x1;
        x1 = temp;
    }
    if (y2 < y1) {
        u32 temp = y2;
        y2 = y1;
        y1 = temp;
    }
    if (x1 < 0) {
        x1 = 0;
    }
    if (y1 < 0) {
        y1 = 0;
    }
    if (x2 > SCREEN_WIDTH) {
        x2 = SCREEN_WIDTH;
    }
    if (y2 > SCREEN_HEIGHT) {
        y2 = SCREEN_HEIGHT;
    }
    s32 cycleadd = 0;
    gDPPipeSync(gDisplayListHead++);
    if (((absi(x1 - x2) % 4) == 0) && (a == 255)) {
        gDPSetCycleType(gDisplayListHead++, G_CYC_FILL);
        gDPSetRenderMode(gDisplayListHead++, G_RM_NOOP, G_RM_NOOP);
        cycleadd = 1;
    } else {
        gDPSetCycleType(gDisplayListHead++, G_CYC_1CYCLE);
        if (a == 255) {
            gDPSetRenderMode(gDisplayListHead++, G_RM_OPA_SURF, G_RM_OPA_SURF2);
        } else {
            gDPSetRenderMode(gDisplayListHead++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
        }
        cycleadd = 0;
    }

    gDPSetFillColor(gDisplayListHead++,
                    (GPACK_RGBA5551(r, g, b, 1) << 16) | GPACK_RGBA5551(r, g, b, 1));
    print_set_envcolour(r, g, b, a);
    gDPFillRectangle(gDisplayListHead++, x1, y1, x2 - cycleadd, y2 - cycleadd);
    gDPPipeSync(gDisplayListHead++);
}

// Same as above, but with rounded edges.
// Follows all the same rules of usage.
void render_blank_box_rounded(s32 x1, s32 y1, s32 x2, s32 y2, u8 r, u8 g, u8 b, u8 a) {
    if (x2 < x1) {
        u32 temp = x2;
        x2 = x1;
        x1 = temp;
    }
    if (y2 < y1) {
        u32 temp = y2;
        y2 = y1;
        y1 = temp;
    }
    if (x1 < 0) {
        x1 = 0;
    }
    if (y1 < 0) {
        y1 = 0;
    }
    if (x2 > SCREEN_WIDTH) {
        x2 = SCREEN_WIDTH;
    }
    if (y2 > SCREEN_HEIGHT) {
        y2 = SCREEN_HEIGHT;
    }
    s32 cycleadd = 0;
    gDPSetCycleType(gDisplayListHead++, G_CYC_1CYCLE);
    if (a == 255) {
        gDPSetRenderMode(gDisplayListHead++, G_RM_OPA_SURF, G_RM_OPA_SURF2);
    } else {
        gDPSetRenderMode(gDisplayListHead++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
    }
    gDPSetFillColor(gDisplayListHead++, GPACK_RGBA5551(r, g, b, 1) << 16 | GPACK_RGBA5551(r, g, b, 1));
    print_set_envcolour(r, g, b, a);
    gDPFillRectangle(gDisplayListHead++, x1 + 4, y1, x2 - 4, y1 + 1);
    gDPFillRectangle(gDisplayListHead++, x1 + 2, y1 + 1, x2 - 2, y1 + 2);
    gDPFillRectangle(gDisplayListHead++, x1 + 1, y1 + 2, x2 - 1, y1 + 4);
    gDPFillRectangle(gDisplayListHead++, x1 + 1, y2 - 4, x2 - 1, y2 - 2);
    gDPFillRectangle(gDisplayListHead++, x1 + 2, y2 - 2, x2 - 2, y2 - 1);
    gDPFillRectangle(gDisplayListHead++, x1 + 4, y2 - 1, x2 - 4, y2);
    if (ABS(x1 - x2) % 4 == 0 && a == 255) {
        gDPSetCycleType(gDisplayListHead++, G_CYC_FILL);
        gDPSetRenderMode(gDisplayListHead++, G_RM_NOOP, G_RM_NOOP);
        cycleadd = 1;
    }
    gDPFillRectangle(gDisplayListHead++, x1, y1 + 4, x2 - cycleadd, y2 - 4 - cycleadd);
    gDPPipeSync(gDisplayListHead++);
}

static s8 shakeToggle, waveToggle, rainbowToggle;
f32 textSize = 1.0f;            // Caller-supplied baseline scale.
static f32 textSizeTemp = 1.0f; // Current <SIZE_...> multiplier.
static f32 textSizeTotal = 1.0f;
static u16 textTempScale = 1024; // Texture step in 5.10 fixed point.
static u8 textHeight;
static u8 topLineHeight; // Tallest glyph on this line.
u8 gMonoSpace = FALSE;

static void set_text_size_params(void) {
    textSizeTotal = textSizeTemp * textSize;
    // Very small size tags can exceed 16 bits. Keep the RDP's low halfword.
    textTempScale = (u32) (1024.0f / textSizeTotal);
    textHeight = 12.0f * textSizeTotal;
    topLineHeight = MAX(textHeight, topLineHeight);
}

// Measure the longest line, or stop after one line for alignment. The light
// renderer treats markup as literal text and always draws at native size.
static ALWAYS_INLINE s32 measure_text(const char *str, u8 font, s32 singleLine, s32 light) {
    s32 width = 0;
    s32 x = 0;
    for (s32 i = 0; str[i] != '\0'; i++) {
        if (!light && str[i] == '<') {
            s32 length = text_iterate_command(str, i, FALSE);
            if (length > 0) {
                i += length - 1;
                continue;
            }
        }
        if (str[i] == '\n') {
            if (singleLine) {
                break;
            }
            x = 0;
            continue;
        }
        s32 textureX;
        s8 offsetY;
        u8 glyphWidth, space;
        get_char_from_byte(&textureX, &x, str[i], &glyphWidth, &space, &offsetY, font);
        x += (space + 1) * textSizeTotal;
        width = MAX(x, width);
    }
    return width;
}

s32 get_text_width(const char *str, s32 font) {
    textSizeTemp = 1.0f;
    textSizeTotal = textSize;
    return measure_text(str, font, FALSE, FALSE);
}

static ALWAYS_INLINE s32 text_line_offset(const char *str, u8 font, s32 align, s32 light) {
    if (align == PRINT_TEXT_ALIGN_LEFT) {
        return 0;
    }
    // Look ahead without applying the line's size changes to earlier glyphs.
    f32 initialSize = textSizeTemp;
    u8 initialHeight = topLineHeight;
    s32 width = measure_text(str, font, TRUE, light);
    if (!light) {
        if (textSizeTemp != initialSize) {
            textSizeTemp = initialSize;
            set_text_size_params();
        }
        topLineHeight = initialHeight;
    }
    return align == PRINT_TEXT_ALIGN_RIGHT ? -width : -(width / 2);
}

s32 get_text_height(const char *str) {
    textSizeTemp = 1.0f;
    textSizeTotal = textSize;
    topLineHeight = 12 * textSizeTotal;
    s32 height = topLineHeight;
    for (s32 i = 0; str[i] != '\0'; i++) {
        if (str[i] == '<') {
            s32 length = text_iterate_command(str, i, FALSE);
            if (length > 0) {
                i += length - 1;
            }
        } else if (str[i] == '\n') {
            height += topLineHeight;
            topLineHeight = 12 * textSizeTotal;
        }
    }
    return height;
}

const Gfx dl_small_text_begin[] = {
    gsDPPipeSync(),
    gsDPSetCycleType(G_CYC_1CYCLE),
    gsDPSetTexturePersp(G_TP_NONE),
    gsDPSetCombineMode(G_CC_FADEA, G_CC_FADEA),
    gsDPSetTextureFilter(G_TF_POINT),
    gsSPEndDisplayList(),
};

static const s8 sTextShakeTable[] = { 1, 1, 1, 1, 0, 1, 0, 0, 0, 1, 1, 0, 1, 0, 0, 1,
                                      1, 1, 0, 1, 0, 0, 0, 0, 1, 1, 0, 1, 0, 1, 0, 0 };

void print_small_text(s32 x, s32 y, const char *str, s32 align, s32 amount, u8 font) {
    s32 textX = 0;
    s32 textPos[2] = { 0, 0 };
    s32 firstGlyph = TRUE;
    f32 wavePos;
    f32 shakePos[2];
    s8 offsetY = 0;
    u8 spaceX = 0;
    u8 widthX = 0;
    u8 shakeTablePos = gGlobalTimer % sizeof(sTextShakeTable);
    struct PPTextFont **fntPtr = segmented_to_virtual(gPuppyPrintFontTable);
    struct PPTextFont *fnt = segmented_to_virtual(fntPtr[font]);

    shakeToggle = 0;
    waveToggle = 0;
    rainbowToggle = 0;
    textSizeTemp = 1.0f;
    set_text_size_params();

    topLineHeight = textHeight;
    textPos[0] = text_line_offset(str, font, align, FALSE);
    gSPDisplayList(gDisplayListHead++, dl_small_text_begin);
    gDPLoadTextureBlock_4bS(gDisplayListHead++, fnt->tex, fnt->fmt, fnt->imW, fnt->imH, 0,
                            (G_TX_NOMIRROR | G_TX_CLAMP), (G_TX_NOMIRROR | G_TX_CLAMP), 0, 0,
                            G_TX_NOLOD, G_TX_NOLOD);

    for (s32 i = 0, j = 0; str[i] != '\0' && (amount <= PRINT_ALL || j < amount); i++, j++) {
        while (str[i] == '<') {
            s32 commandOffset = text_iterate_command(str, i, TRUE);
            if (commandOffset == 0) {
                break;
            }
            i += commandOffset;
        }
        if (str[i] == '\0') {
            break;
        }
        if (str[i] == '\n') {
            textPos[1] += topLineHeight;
            topLineHeight = (f32) fnt->txH * textSizeTotal;
            textPos[0] = text_line_offset(str + i + 1, font, align, FALSE);
            continue;
        }

        if (shakeToggle) {
            shakePos[0] = (sTextShakeTable[shakeTablePos++] * textSizeTotal);
            if (shakeTablePos == sizeof(sTextShakeTable)) {
                shakeTablePos = 0;
            }
            shakePos[1] = sTextShakeTable[shakeTablePos++] * textSizeTotal;
            if (shakeTablePos == sizeof(sTextShakeTable)) {
                shakeTablePos = 0;
            }
        } else {
            shakePos[0] = 0;
            shakePos[1] = 0;
        }

        if (waveToggle) {
            wavePos = ((sins((gGlobalTimer * 3000) + (j * 10000))) * 2) * textSizeTotal;
        } else {
            wavePos = 0;
        }

        get_char_from_byte(&textX, &textPos[0], str[i], &widthX, &spaceX, &offsetY, font);
        if (str[i] != ' ' && str[i] != '\t') {
            if (firstGlyph) {
                firstGlyph = FALSE;
                if (gCurrEnvCol[3] > 250) {
                    gDPSetRenderMode(gDisplayListHead++, G_RM_TEX_EDGE, G_RM_TEX_EDGE2);
                } else {
                    gDPSetRenderMode(gDisplayListHead++, G_RM_XLU_SURF, G_RM_XLU_SURF);
                }
            }

            gSPScisTextureRectangle(
                gDisplayListHead++, (x + textPos[0] + (s16) (shakePos[0])) * 4,
                (y + textPos[1] + (s16) ((shakePos[1] + offsetY + wavePos))) * 4,
                (x + textPos[0] + (s16) ((shakePos[0] + (widthX * textSizeTotal)))) * 4,
                (y + textPos[1] + (s16) ((wavePos + offsetY + shakePos[1] + textHeight))) * 4,
                G_TX_RENDERTILE, (textX << 6) + (textX == 256), 0, textTempScale, textTempScale);
        }
        textPos[0] += (spaceX + 1) * textSizeTotal;
    }

    gSPDisplayList(gDisplayListHead++, dl_rgba16_text_end);

    // Match the white environment color restored by dl_rgba16_text_end.
    gCurrEnvCol[0] = gCurrEnvCol[1] = gCurrEnvCol[2] = gCurrEnvCol[3] = 255;
}

// Render literal, unscaled text using the caller's environment color.
void print_small_text_light(s32 x, s32 y, const char *str, s32 align, s32 amount, u8 font) {
    s32 textX = 0;
    s32 textPos[2] = { 0, 0 };
    s32 firstGlyph = TRUE;
    s8 offsetY = 0;
    u8 spaceX = 0;
    u8 widthX = 0;
    struct PPTextFont **fntPtr = segmented_to_virtual(gPuppyPrintFontTable);
    struct PPTextFont *fnt = segmented_to_virtual(fntPtr[font]);

    textSizeTotal = 1.0f;
    textPos[0] = text_line_offset(str, font, align, TRUE);
    gSPDisplayList(gDisplayListHead++, dl_small_text_begin);
    gDPLoadTextureBlock_4bS(gDisplayListHead++, fnt->tex, fnt->fmt, fnt->imW, fnt->imH, 0,
                            (G_TX_NOMIRROR | G_TX_CLAMP), (G_TX_NOMIRROR | G_TX_CLAMP), 0, 0,
                            G_TX_NOLOD, G_TX_NOLOD);

    for (s32 i = 0; str[i] != '\0' && (amount <= PRINT_ALL || i < amount); i++) {
        if (str[i] == '\n') {
            textPos[1] += 12;
            textPos[0] = text_line_offset(str + i + 1, font, align, TRUE);
            continue;
        }

        get_char_from_byte(&textX, &textPos[0], str[i], &widthX, &spaceX, &offsetY, font);
        if (str[i] != ' ' && str[i] != '\t') {
            if (firstGlyph) {
                firstGlyph = FALSE;
                if (gCurrEnvCol[3] > 250) {
                    gDPSetRenderMode(gDisplayListHead++, G_RM_TEX_EDGE, G_RM_TEX_EDGE2);
                } else {
                    gDPSetRenderMode(gDisplayListHead++, G_RM_XLU_SURF, G_RM_XLU_SURF);
                }
            }

            gSPScisTextureRectangle(gDisplayListHead++, (x + textPos[0]) * 4,
                                    (y + textPos[1] + offsetY) * 4, (x + textPos[0] + widthX) * 4,
                                    (y + textPos[1] + offsetY + fnt->txH) * 4, G_TX_RENDERTILE,
                                    (textX << 6) + (textX == 256), 0, 1024, 1024);
        }
        textPos[0] += (spaceX + 1);
    }

    gSPDisplayList(gDisplayListHead++, dl_rgba16_text_end);

    // Match the white environment color restored by dl_rgba16_text_end.
    gCurrEnvCol[0] = gCurrEnvCol[1] = gCurrEnvCol[2] = gCurrEnvCol[3] = 255;
}

void print_outline_labels(const struct OutlineLabel *labels, s32 count) {
    struct PPTextFont **fonts = segmented_to_virtual(gPuppyPrintFontTable);
    struct PPTextFont *font = segmented_to_virtual(fonts[FONT_OUTLINE]);

    gSPDisplayList(gDisplayListHead++, dl_small_text_begin);
    gDPLoadTextureBlock_4bS(gDisplayListHead++, font->tex, font->fmt, font->imW, font->imH, 0,
                            G_TX_CLAMP, G_TX_CLAMP, 0, 0, G_TX_NOLOD, G_TX_NOLOD);
    gDPSetRenderMode(gDisplayListHead++, G_RM_TEX_EDGE, G_RM_TEX_EDGE2);
    for (s32 i = 0; i < count; i++) {
        const struct OutlineLabel *label = &labels[i];
        s32 textureX, offsetX = 0;
        u8 width, spacing;
        s8 offsetY;
        print_set_envcolour(label->color[0], label->color[1], label->color[2], 255);
        get_char_from_byte(&textureX, &offsetX, label->letter, &width, &spacing, &offsetY,
                           FONT_OUTLINE);
        s32 x = label->x + offsetX;
        s32 y = label->y + offsetY;
        gSPScisTextureRectangle(gDisplayListHead++, x * 4, y * 4, (x + width) * 4, (y + font->txH) * 4,
                                G_TX_RENDERTILE, (textureX << 6) + (textureX == 256), 0, 1024, 1024);
    }
    gSPDisplayList(gDisplayListHead++, dl_rgba16_text_end);
    gCurrEnvCol[0] = gCurrEnvCol[1] = gCurrEnvCol[2] = gCurrEnvCol[3] = 255;
}

static void print_stick_readout(const struct PPTextFont *font, s32 left, struct StickReadout *stick,
                                s32 paired) {
    struct ReadoutGlyph {
        s16 textureX;
        u8 width;
        u8 advance;
    } glyphs[14];
    s32 width[2] = { 0, 0 };

    // The paired label extends three pixels left of the angle.
    const s32 angleLength = paired ? 7 : 6;
    const s32 length = angleLength + 7;
    for (s32 i = 0; i < length; i++) {
        s32 textureX, offset = 0;
        s8 offsetY;
        u8 glyphWidth, space;
        const s32 isPower = i >= angleLength;
        const u8 letter = isPower ? stick->power[i - angleLength] : stick->angle[i];
        get_char_from_byte(&textureX, &offset, letter, &glyphWidth, &space, &offsetY, FONT_OUTLINE);
        if (paired && i == 0) {
            space += 2;
        }
        glyphs[i] = (struct ReadoutGlyph){ textureX, glyphWidth, space + 1 };
        width[isPower] += (space + 1) * textSizeTotal;
    }

    // Single-stick rows share the housing center. Include the degree sprite and its gap.
    s32 start = paired ? left + 3 : left - (width[0] + 6) / 2;
    s32 y = stick->y;
    s32 x = start;
    for (s32 i = 0; i < length; i++) {
        if (i == angleLength) {
            x = paired ? left + 109 - width[1] : left - width[1] / 2;
            if (!paired) {
                y += STICK_READOUT_HEIGHT;
            }
        }
        const struct ReadoutGlyph *glyph = &glyphs[i];
        s32 textureX = glyph->textureX;
        gSPScisTextureRectangle(gDisplayListHead++, x * 4, y * 4, (x + glyph->width) * 4,
                                (y + font->txH) * 4, G_TX_RENDERTILE,
                                (textureX << 6) + (textureX == 256), 0, 1024, 1024);
        x += glyph->advance;
    }
    stick->degreeX = start + width[0] + 1;
}

// Cache only rectangle commands; texture and render state remain live each call.
// Copies live in the current graphics pool, so the CPU cache is never read by the RSP.
void print_outline_readouts(s32 left, struct StickReadout *sticks, s32 paired) {
    struct ReadoutKey {
        char angle[2][7];
        char power[2][7];
        s32 y[2], left, paired, monoSpace;
        f32 size;
        const struct PPTextFont *font;
        const u8 *kern;
        const u16 *offset;
        u8 txW, txH;
    } key;
    static struct {
        // Two paired sticks, fourteen glyphs each, three Gfx words per rectangle.
        Gfx commands[2 * 14 * 3];
        struct ReadoutKey key;
        s32 count, degree[2], valid;
    } cache;
    struct PPTextFont **fonts = segmented_to_virtual(gPuppyPrintFontTable);
    struct PPTextFont *font = segmented_to_virtual(fonts[FONT_OUTLINE]);
    const s32 count = paired ? 2 : 1;

    textSizeTemp = 1.0f;
    textSizeTotal = textSize;
    memset(&key, 0, sizeof(key));
    for (s32 i = 0; i < count; i++) {
        // The single-stick angle uses only six bytes.
        memcpy(key.angle[i], sticks[i].angle, paired ? 7 : 6);
        memcpy(key.power[i], sticks[i].power, 7);
        key.y[i] = sticks[i].y;
    }
    key.left = left;
    key.paired = paired;
    key.monoSpace = gMonoSpace;
    key.size = textSize;
    key.font = font;
    key.kern = font->kern;
    key.offset = font->offset;
    key.txW = font->txW;
    key.txH = font->txH;
    // Font metrics and their tables are immutable assets; include their identities
    // and dimensions so switching fonts or spacing modes invalidates geometry.
    if (!cache.valid || memcmp(&cache.key, &key, sizeof(key)) != 0) {
        Gfx *savedHead = gDisplayListHead;
        gDisplayListHead = cache.commands;
        print_stick_readout(font, left, &sticks[0], paired);
        if (paired) {
            print_stick_readout(font, left, &sticks[1], TRUE);
        }
        cache.count = gDisplayListHead - cache.commands;
        gDisplayListHead = savedHead;
        memcpy(&cache.key, &key, sizeof(key));
        for (s32 i = 0; i < count; i++) {
            cache.degree[i] = sticks[i].degreeX;
        }
        cache.valid = TRUE;
    }
    for (s32 i = 0; i < count; i++) {
        sticks[i].degreeX = cache.degree[i];
    }
    gSPDisplayList(gDisplayListHead++, dl_small_text_begin);
    gDPLoadTextureBlock_4bS(gDisplayListHead++, font->tex, font->fmt, font->imW, font->imH, 0,
                            G_TX_CLAMP, G_TX_CLAMP, 0, 0, G_TX_NOLOD, G_TX_NOLOD);
    gDPSetRenderMode(gDisplayListHead++, G_RM_TEX_EDGE, G_RM_TEX_EDGE2);
    memcpy(gDisplayListHead, cache.commands, cache.count * sizeof(Gfx));
    gDisplayListHead += cache.count;
    gSPDisplayList(gDisplayListHead++, dl_rgba16_text_end);
    gCurrEnvCol[0] = gCurrEnvCol[1] = gCurrEnvCol[2] = gCurrEnvCol[3] = 255;
}

// Return color hex nibble
s32 get_hex_value_at_offset(const char *str, s32 primaryOffset, u32 nibbleOffset,
                            u32 garbageReturnsEnv) {
    s32 val = str[primaryOffset + nibbleOffset];
    s32 shiftVal = 4 * ((nibbleOffset + 1) % 2);

    if (nibbleOffset > 7) {
        garbageReturnsEnv = FALSE;
    }

    if (val >= 'A' && val <= 'F') {
        return (val - 'A' + 0xA) << shiftVal;
    }
    if (val >= 'a' && val <= 'f') {
        return (val - 'a' + 0xA) << shiftVal;
    }
    if (val >= '0' && val <= '9') {
        return (val - '0') << shiftVal;
    }

    if (garbageReturnsEnv) { // Return gCurrEnvCol color value
        return gCurrEnvCol[nibbleOffset / 2] & (0x0F << shiftVal);
    }

    // Just return 0 otherwise
    return 0;
}

s32 text_iterate_command(const char *str, s32 i, s32 runCMD) {
    s32 len = 0;
    const char *newStr = &str[i];

    while (newStr[len] != '>' && newStr[len] != '\0') {
        len++;
    }
    if (newStr[len] != '>') {
        return 0;
    }

    len++;

    // Size affects both measurement and rendering. 100 is the baseline scale.
    if (len == 10 && strncmp(newStr, "<SIZE_", 6) == 0) {
        textSizeTemp = (newStr[6] - '0');
        textSizeTemp += (newStr[7] - '0') / 10.0f;
        textSizeTemp += (newStr[8] - '0') / 100.0f;
        textSizeTemp = CLAMP(textSizeTemp, 0.01f, 10.0f);
        set_text_size_params();
    } else if (len == 14 && strncmp(newStr, "<COL_", 5) == 0) {
        // Non-hex digits keep the corresponding environment color nibble.
        if (!runCMD) {
            return len;
        }

        s32 rgba[4];

        for (s32 j = 0; j < 4; j++) {
            rgba[j] = get_hex_value_at_offset(newStr, 5, 2 * j, TRUE)
                      | get_hex_value_at_offset(newStr, 5, (2 * j) + 1, TRUE);
        }

        rainbowToggle = 0;
        gDPSetEnvColor(gDisplayListHead++, (Color) rgba[0], (Color) rgba[1], (Color) rgba[2],
                       (Color) rgba[3]); // Don't use print_set_envcolour here
    } else if (len == 27 && strncmp(newStr, "<FADE_", 6) == 0) {
        // Interpolate between two RGBA colors at the given speed.
        if (!runCMD) {
            return len;
        }

        s32 rgba[4];

        // Find transition speed and set timer value
        s32 spd = get_hex_value_at_offset(newStr, 24, 0, FALSE)
                  | get_hex_value_at_offset(newStr, 24, 1, FALSE);
        f32 sTimer = sins(gGlobalTimer * spd * 50);

        for (s32 j = 0; j < 4; j++) {
            s32 col1 = get_hex_value_at_offset(newStr, 6, 2 * j, TRUE)
                       | get_hex_value_at_offset(newStr, 6, (2 * j) + 1, TRUE);
            s32 col2 = get_hex_value_at_offset(newStr, 15, 2 * j, TRUE)
                       | get_hex_value_at_offset(newStr, 15, (2 * j) + 1, TRUE);

            // Final color value determined by median of two colors + a point in the end-to-end width of
            // the difference between the two colors. Said point changes based on the sTimer value in
            // the form of a sine wave, which helps to create the fading effect.
            rgba[j] = ((col1 + col2) / 2) + (s32) (sTimer * ((col1 - col2) / 2));
        }

        rainbowToggle = 0;
        gDPSetEnvColor(gDisplayListHead++, (Color) rgba[0], (Color) rgba[1], (Color) rgba[2],
                       (Color) rgba[3]); // Don't use print_set_envcolour here
    } else if (len == 9 && strncmp(newStr, "<RAINBOW>", 9) == 0) {
        if (!runCMD) {
            return len;
        }

        rainbowToggle ^= 1;
        if (rainbowToggle) {
            s32 r = (coss(gGlobalTimer * 600) + 1) * 127;
            s32 g = (coss((gGlobalTimer * 600) + (0x10000 / 3)) + 1) * 127;
            s32 b = (coss((gGlobalTimer * 600) - (0x10000 / 3)) + 1) * 127;
            gDPSetEnvColor(gDisplayListHead++, (Color) r, (Color) g, (Color) b,
                           (Color) gCurrEnvCol[3]); // Don't use print_set_envcolour here, also opt to
                                                    // use alpha value from gCurrEnvCol
        } else {
            gDPSetEnvColor(gDisplayListHead++, (Color) gCurrEnvCol[0], (Color) gCurrEnvCol[1],
                           (Color) gCurrEnvCol[2], (Color) gCurrEnvCol[3]); // Reset text to envcolor
        }
    } else if (len == 7 && strncmp(newStr, "<SHAKE>", 7) == 0) {
        if (!runCMD) {
            return len;
        }

        shakeToggle ^= 1;
    } else if (len == 6 && strncmp(newStr, "<WAVE>", 6) == 0) {
        if (!runCMD) {
            return len;
        }

        waveToggle ^= 1;
    } else {
        return 0; // Invalid command string; display everything inside to make this clear to the user.
    }

    return len;
}

void get_char_from_byte(s32 *textX, s32 *textPos, u8 letter, u8 *wideX, u8 *spaceX, s8 *offsetY,
                        u8 font) {
    *offsetY = 0;
    struct PPTextFont **fntPtr = segmented_to_virtual(gPuppyPrintFontTable);
    struct PPTextFont *fnt = segmented_to_virtual(fntPtr[font]);

    if (letter == ' ') {
        *spaceX = 2;
        return;
    }

    if (letter == '\t') {
        s32 offset = (*textPos % TAB_WIDTH);
        if (offset == TAB_WIDTH - 1) {
            offset -= TAB_WIDTH;
        }
        *textPos += TAB_WIDTH - offset - 1;
        *spaceX = 0;
        return;
    }

    // All four font tables cover printable ASCII from '!' through '~'.
    u32 index = letter - '!';
    if (index > '~' - '!') {
        index = '?' - '!';
    }
    if (fnt->kern == NULL || gMonoSpace) {
        *spaceX = fnt->txW;
    } else {
        u8 *kern = segmented_to_virtual(fnt->kern);
        *spaceX = kern[index];
    }
    if (fnt->offset == NULL) {
        *textX = index >> 2;
        *wideX = fnt->txW;
    } else {
        u16 *off = segmented_to_virtual(fnt->offset);
        *textX = off[index] >> 1;
        *wideX = (off[index + 1] - off[index]);
    }

    if (letter == 'g' || letter == 'q' || letter == 'j' || letter == 'p' || letter == 'y') {
        *offsetY = 2 * textSizeTotal;
    }
}

// Because we're using bcopy when both reading and writing to the text buffer, this doesn't care about
// alignment with the multi-byte types.
struct PuppyprintDeferredBufferHeader {
    u16 x;
    u16 y;
    u8 red;
    u8 green;
    u8 blue;
    u8 alpha;
    u8 alignment;
    u8 textBufferLength;
    u8 font;
    u8 isLightText;
};

static u8 gIsLightText = FALSE;

// Each deferred record contains the header followed by a NUL-terminated string.
#define HEADERSIZE sizeof(struct PuppyprintDeferredBufferHeader)
#define MAX_U8_STRING_SIZE (U8_MAX - 1) // Needs 255th character reserved for null terminator
void print_small_text_buffered(s32 x, s32 y, const char *str, u8 align, s32 amount, u8 font) {
    s32 strLen = strlen(str);

    if (amount <= PRINT_ALL || amount > MAX_U8_STRING_SIZE) {
        amount = MAX_U8_STRING_SIZE;
    }

    amount = MIN(strLen, amount);
    if (amount <= 0) {
        return; // No point in printing an empty string
    }

    // Compare the cursor position and the string length with null terminator, plus 12 (header size) and
    // return if it overflows.
    if (sPuppyprintTextBufferPos + HEADERSIZE + (u8) amount + 1 > sizeof(sPuppyprintTextBuffer)) {
        return;
    }

    x += 0x8000;
    y += 0x8000;

    struct PuppyprintDeferredBufferHeader header;
    header.x = (x & 0xFFFF);
    header.y = (y & 0xFFFF);
    header.red = gCurrEnvCol[0];
    header.green = gCurrEnvCol[1];
    header.blue = gCurrEnvCol[2];
    header.alpha = gCurrEnvCol[3];
    header.alignment = align;
    header.textBufferLength = (u8) amount;
    header.font = font;
    header.isLightText = gIsLightText;

    bcopy(&header, &sPuppyprintTextBuffer[sPuppyprintTextBufferPos], HEADERSIZE);
    sPuppyprintTextBufferPos += HEADERSIZE;
    bcopy(str, &sPuppyprintTextBuffer[sPuppyprintTextBufferPos], header.textBufferLength);
    sPuppyprintTextBufferPos += header.textBufferLength;
    sPuppyprintTextBuffer[sPuppyprintTextBufferPos++] =
        '\0'; // Apply null terminator onto end of string
}

void print_small_text_buffered_light(s32 x, s32 y, const char *str, u8 align, s32 amount, u8 font) {
    gIsLightText = TRUE;
    print_small_text_buffered(x, y, str, align, amount, font);
    gIsLightText = FALSE;
}

void puppyprint_print_deferred(void) {
    if (sPuppyprintTextBufferPos == 0) {
        return;
    }
    bzero(&gCurrEnvCol, sizeof(ColorRGBA));
    print_set_envcolour(255, 255, 255, 255);

    for (u32 i = 0; i < sPuppyprintTextBufferPos;) {
        struct PuppyprintDeferredBufferHeader header;
        bcopy(&sPuppyprintTextBuffer[i], &header, HEADERSIZE);
        i += HEADERSIZE;

        s32 x = header.x;
        s32 y = header.y;
        x -= 0x8000;
        y -= 0x8000;
        ColorRGBA originalEnvCol = { gCurrEnvCol[0], gCurrEnvCol[1], gCurrEnvCol[2], gCurrEnvCol[3] };
        print_set_envcolour(header.red, header.green, header.blue, header.alpha);

        char *text = (char *) &sPuppyprintTextBuffer[i];
        if (header.isLightText) {
            print_small_text_light(x, y, text, header.alignment, header.textBufferLength, header.font);
        } else {
            print_small_text(x, y, text, header.alignment, header.textBufferLength, header.font);
        }

        print_set_envcolour(originalEnvCol[0], originalEnvCol[1], originalEnvCol[2], originalEnvCol[3]);
        i += header.textBufferLength + 1; // Null terminator not accounted for by text buffer length
    }

    // Reset the position back to zero, effectively clearing the buffer.
    sPuppyprintTextBufferPos = 0;
}

#endif
