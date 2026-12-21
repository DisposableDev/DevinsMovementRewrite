#include <PR/ultratypes.h>

#include "config.h"
#include "area.h"
#include "sm64.h"
#include "segments.h"
#include "gfx_dimensions.h"
#include "behavior_data.h"
#include "behavior_actions.h"
#include "game_init.h"
#include "object_list_processor.h"
#include "engine/surface_load.h"
#include "engine/persistent_surfaces.h"
#include "ingame_menu.h"
#include "screen_transition.h"
#include "shadow.h"
#include "mario.h"
#include "mario_actions_cutscene.h"
#include "print.h"
#include "hud.h"
#include "audio/external.h"
#include "rendering_graph_node.h"
#include "level_update.h"
#include "engine/geo_layout.h"
#include "save_file.h"
#include "level_table.h"
#include "dialog_ids.h"
#include "segment_symbols.h"
#include "levels/castle_inside/area_bank.h"
#include "puppyprint.h"
#include "debug_box.h"
#include "debugger/assert.h"
#include "engine/colors.h"
#include "profiling.h"
#ifdef S2DEX_TEXT_ENGINE
#include "s2d_engine/init.h"
#endif

struct SpawnInfo gPlayerSpawnInfos[1];
struct GraphNode *gGraphNodePointers[MODEL_ID_COUNT];
struct Area gAreaData[AREA_COUNT];

static struct Area *sResidentAreaBanks;
static struct Area *sResidentCourseTextureBank;
static u32 sResidentCastleAreaBankFlags;

struct WarpTransition gWarpTransition;

s16 gCurrCourseNum;
s16 gCurrActNum = 1;
s16 gCurrAreaIndex;
s16 gSavedCourseNum;
s16 gMenuOptSelectIndex;
s16 gSaveOptSelectIndex;

struct SpawnInfo *gMarioSpawnInfo = &gPlayerSpawnInfos[0];
struct GraphNode **gLoadedGraphNodes = gGraphNodePointers;
struct Area *gAreas = gAreaData;
struct Area *gCurrentArea = NULL;
struct CreditsEntry *gCurrCreditsEntry = NULL;

Vp *gViewportOverride = NULL;
Vp *gViewportClip = NULL;
s16 gWarpTransDelay = 0;
RGBA16FILL gFBSetColor = 0;
RGBA16FILL gWarpTransFBSetColor = 0;
Color gWarpTransRed = 0;
Color gWarpTransGreen = 0;
Color gWarpTransBlue = 0;
s16 gCurrSaveFileNum = 1;
s16 gCurrLevelNum = LEVEL_MIN;

/*
 * The following two tables are used in get_mario_spawn_type() to determine spawn type
 * from warp behavior.
 * When looping through sWarpBhvSpawnTable, if the behavior function in the table matches
 * the spawn behavior executed, the index of that behavior is used with sSpawnTypeFromWarpBhv
 */

const BehaviorScript *sWarpBhvSpawnTable[] = {
    bhvDoorWarp,
    bhvStar,
    bhvExitPodiumWarp,
    bhvWarp,
    bhvWarpPipe,
    bhvFadingWarp,
    bhvInstantActiveWarp,
    bhvAirborneWarp,
    bhvHardAirKnockBackWarp,
    bhvSpinAirborneCircleWarp,
    bhvDeathWarp,
    bhvSpinAirborneWarp,
    bhvFlyingWarp,
    bhvSwimmingWarp,
    bhvPaintingStarCollectWarp,
    bhvPaintingDeathWarp,
    bhvAirborneStarCollectWarp,
    bhvAirborneDeathWarp,
    bhvLaunchStarCollectWarp,
    bhvLaunchDeathWarp,
};

u8 sSpawnTypeFromWarpBhv[] = {
    MARIO_SPAWN_DOOR_WARP,
    MARIO_SPAWN_IDLE,
    MARIO_SPAWN_PIPE,
    MARIO_SPAWN_PIPE,
    MARIO_SPAWN_PIPE,
    MARIO_SPAWN_TELEPORT,
    MARIO_SPAWN_INSTANT_ACTIVE,
    MARIO_SPAWN_AIRBORNE,
    MARIO_SPAWN_HARD_AIR_KNOCKBACK,
    MARIO_SPAWN_SPIN_AIRBORNE_CIRCLE,
    MARIO_SPAWN_DEATH,
    MARIO_SPAWN_SPIN_AIRBORNE,
    MARIO_SPAWN_FLYING,
    MARIO_SPAWN_SWIMMING,
    MARIO_SPAWN_PAINTING_STAR_COLLECT,
    MARIO_SPAWN_PAINTING_DEATH,
    MARIO_SPAWN_AIRBORNE_STAR_COLLECT,
    MARIO_SPAWN_AIRBORNE_DEATH,
    MARIO_SPAWN_LAUNCH_STAR_COLLECT,
    MARIO_SPAWN_LAUNCH_DEATH,
};

Vp gViewport = { {
    { 640, 480, 511, 0 },
    { 640, 480, 511, 0 },
} };

#if MULTILANG
const char *gNoControllerMsg[] = {
    "NO CONTROLLER",
    "MANETTE DEBRANCHEE",
    "CONTROLLER FEHLT",
};
#endif

void override_viewport_and_clip(Vp *vpOverride, Vp *vpClip, Color red, Color green, Color blue) {
    RGBA16 color = ((red >> 3) << IDX_RGBA16_R) | ((green >> 3) << IDX_RGBA16_G)
                   | ((blue >> 3) << IDX_RGBA16_B) | MSK_RGBA16_A;

    gFBSetColor = (color << 16) | color;
    gViewportOverride = vpOverride;
    gViewportClip = vpClip;
}

void set_warp_transition_rgb(Color red, Color green, Color blue) {
    RGBA16 warpTransitionRGBA16 = ((red >> 3) << IDX_RGBA16_R) | ((green >> 3) << IDX_RGBA16_G)
                                  | ((blue >> 3) << IDX_RGBA16_B) | MSK_RGBA16_A;

    gWarpTransFBSetColor = (warpTransitionRGBA16 << 16) | warpTransitionRGBA16;
    gWarpTransRed = red;
    gWarpTransGreen = green;
    gWarpTransBlue = blue;
}

void print_intro_text(void) {
#if MULTILANG
    s32 language = eu_get_language();
#endif
    if ((gGlobalTimer & 31) < 20) {
        if (gControllerBits == 0) {
#if MULTILANG
            print_text_centered(SCREEN_CENTER_X, 20, gNoControllerMsg[language]);
#else
            print_text_centered(SCREEN_CENTER_X, 20, "NO CONTROLLER");
#endif
        } else {
#ifdef VERSION_EU
            print_text(20, 20, "START");
#else
            print_text_centered(60, 38, "PRESS");
            print_text_centered(60, 20, "START");
#endif
        }
    }
}

u32 get_mario_spawn_type_from_behavior(const BehaviorScript *behavior) {
    s32 i;

    for (i = 0; i < ARRAY_COUNT(sWarpBhvSpawnTable); i++) {
        if (sWarpBhvSpawnTable[i] == behavior) {
            return sSpawnTypeFromWarpBhv[i];
        }
    }
    return MARIO_SPAWN_NONE;
}

u32 get_mario_spawn_type(struct Object *obj) {
    return get_mario_spawn_type_from_behavior(
        virtual_to_segmented(SEGMENT_BEHAVIOR_DATA, obj->behavior));
}

struct ObjectWarpNode *area_get_warp_node(u8 id) {
    struct ObjectWarpNode *node = NULL;

    for (node = gCurrentArea->warpNodes; node != NULL; node = node->next) {
        if (node->node.id == id) {
            break;
        }
    }
    return node;
}

struct Object *get_destination_warp_object(u8 warpDestId) {
    struct GraphNode *first = gObjParentGraphNode.children;
    if (first == NULL) {
        return NULL;
    }

    struct GraphNode *child = first;
    do {
        if (child->type == GRAPH_NODE_TYPE_OBJECT) {
            struct Object *obj = (struct Object *) child;
            u8 bparam2 = GET_BPARAM2(obj->oBehParams);
            if (warpDestId == bparam2 && obj->activeFlags != ACTIVE_FLAG_DEACTIVATED
                && get_mario_spawn_type(obj) != MARIO_SPAWN_NONE) {
                return obj;
            }
        }
        child = child->next;
    } while (child != first);

    return NULL;
}

static const struct CastleAreaBankHeader *get_castle_area_bank_header(void) {
    const struct CastleAreaBankHeader *header =
        segmented_to_virtual((const void *) SEG_ADDRESS(SEGMENT_AREA_DATA));

    if (header->magic != CASTLE_AREA_BANK_MAGIC) {
        return NULL;
    }
    return header;
}

static void apply_area_bank_header(struct Area *area) {
    sResidentCastleAreaBankFlags = 0;
    if (gCurrLevelNum != LEVEL_CASTLE || area->assets.start == NULL) {
        return;
    }

    const struct CastleAreaBankHeader *header = get_castle_area_bank_header();
    if (header == NULL) {
        return;
    }

    sResidentCastleAreaBankFlags = header->flags;
    if ((header->flags & CASTLE_AREA_BANK_HAS_TERRAIN) != 0) {
        area->terrainData = segmented_to_virtual(header->terrainData);
        area->surfaceRooms = segmented_to_virtual(header->surfaceRooms);
    }
}

static s32 area_uses_castle_course_textures(void) {
    return (sResidentCastleAreaBankFlags & CASTLE_AREA_BANK_LOAD_COURSE_TEXTURES) != 0;
}

static void release_area_banks(void) {
    if (sResidentAreaBanks == NULL && sResidentCourseTextureBank == NULL) {
        return;
    }

    // The previous graphics task may still read the outgoing banks.
    wait_for_graphics_task();
    if (sResidentAreaBanks != NULL) {
        if ((sResidentCastleAreaBankFlags & CASTLE_AREA_BANK_HAS_TERRAIN) != 0) {
            sResidentAreaBanks->terrainData = NULL;
            sResidentAreaBanks->surfaceRooms = NULL;
        }
        if (sResidentAreaBanks->assets.start != NULL) {
            set_segment_base_addr(SEGMENT_AREA_DATA, NULL);
#ifdef PUPPYPRINT_DEBUG
            set_segment_memory_printout(SEGMENT_AREA_DATA, 0);
#endif
        }
    }
    if (sResidentAreaBanks != NULL && sResidentAreaBanks->skybox.start != NULL) {
        set_segment_base_addr(SEGMENT_SKYBOX, NULL);
#ifdef PUPPYPRINT_DEBUG
        set_segment_memory_printout(SEGMENT_SKYBOX, 0);
#endif
    }
    if (sResidentCourseTextureBank != NULL) {
        set_segment_base_addr(SEGMENT_TEXTURE, NULL);
#ifdef PUPPYPRINT_DEBUG
        set_segment_memory_printout(SEGMENT_TEXTURE, 0);
#endif
        sResidentCourseTextureBank = NULL;
    }
    sResidentAreaBanks = NULL;
    sResidentCastleAreaBankFlags = 0;
}

void clear_areas(void) {
    game_render_set_area_ready(FALSE);
    release_area_banks();
    reset_shadow_floor_cache();
    profiler_reset_panel();
    geo_reset_shadow_matrix_cache();
    release_level_collision_caches();
    yoshi_credit_sign_area_exit();
    save_file_flush_castle_secret();
    invalidate_static_wall_height_index();
    s32 i, j;

    gCurrentArea = NULL;
    gWarpTransition.isActive = FALSE;
    gWarpTransition.pauseRendering = FALSE;
    gMarioSpawnInfo->areaIndex = -1;
    gCamera = NULL;

    for (i = 0; i < AREA_COUNT; i++) {
        gAreaData[i].index = i;
        gAreaData[i].flags = AREA_FLAG_UNLOAD;
        gAreaData[i].terrainType = TERRAIN_GRASS;
        gAreaData[i].graphNode = NULL;
        gAreaData[i].terrainData = NULL;
        gAreaData[i].surfaceRooms = NULL;
        gAreaData[i].macroObjects = NULL;
        gAreaData[i].warpNodes = NULL;
        gAreaData[i].paintingWarpNodes = NULL;
        gAreaData[i].instantWarps = NULL;
        gAreaData[i].objectSpawnInfos = NULL;
        gAreaData[i].camera = NULL;
        gAreaData[i].unused = NULL;
        for (j = 0; j < ARRAY_COUNT(gAreaData[i].whirlpools); j++) {
            gAreaData[i].whirlpools[j] = NULL;
        }
        gAreaData[i].dialog[0] = DIALOG_NONE;
        gAreaData[i].dialog[1] = DIALOG_NONE;
        gAreaData[i].musicParam = 0;
        gAreaData[i].musicParam2 = 0;
        gAreaData[i].useEchoOverride = FALSE;
        gAreaData[i].echoOverride = 0;
        gAreaData[i].assets = (struct AreaBank){ NULL, NULL };
        gAreaData[i].skybox = (struct AreaBank){ NULL, NULL };
#ifdef BETTER_REVERB
        gAreaData[i].betterReverbPreset = 0;
#endif
    }
}

void clear_area_graph_nodes(void) {
    s32 i;

    geo_reset_animated_rig_plan();
    if (gCurrentArea != NULL) {
        geo_call_global_function_nodes(&gCurrentArea->graphNode->node, GEO_CONTEXT_AREA_UNLOAD);
        gCurrentArea = NULL;
        gWarpTransition.isActive = FALSE;
    }

    for (i = 0; i < AREA_COUNT; i++) {
        if (gAreaData[i].graphNode != NULL) {
            geo_call_global_function_nodes(&gAreaData[i].graphNode->node, GEO_CONTEXT_AREA_INIT);
            gAreaData[i].graphNode = NULL;
        }
    }
}

static void load_area_banks(struct Area *area) {
    if (area->assets.start != NULL) {
        void *assets = load_segment_decompress(SEGMENT_AREA_DATA, area->assets.start, area->assets.end);
        aggressf(assets != NULL, "Unable to load assets for level %d area %d", gCurrLevelNum,
                 area->index);
        sResidentAreaBanks = area;
        apply_area_bank_header(area);
    }
    if (area_uses_castle_course_textures()) {
        void *textures =
            load_segment_decompress(SEGMENT_TEXTURE, _castle_inside_texturesSegmentRomStart,
                                    _castle_inside_texturesSegmentRomEnd);
        aggressf(textures != NULL, "Unable to load Castle course textures for area %d", area->index);
        sResidentCourseTextureBank = area;
    }
    if (area->skybox.start != NULL) {
        void *skybox = load_segment_decompress(SEGMENT_SKYBOX, area->skybox.start, area->skybox.end);
        aggressf(skybox != NULL, "Unable to load skybox for level %d area %d", gCurrLevelNum,
                 area->index);
        sResidentAreaBanks = area;
    }
}

s32 area_is_defined(s32 index) {
    return (u32) index < AREA_COUNT && gAreaData[index].graphNode != NULL;
}

void load_area(s32 index) {
    if (gCurrentArea == NULL && area_is_defined(index)) {
        gCurrentArea = &gAreaData[index];
        gMarioState->area = gCurrentArea;
        gCurrAreaIndex = gCurrentArea->index;
        // Moles can check for nearby holes before the new area's holes link themselves.
        monty_mole_reset_holes();
        invalidate_static_wall_height_index();
        persistent_surfaces_release_area();
        release_area_banks();
        reset_shadow_floor_cache();
        profiler_reset_panel();
        geo_reset_shadow_matrix_cache();
        main_pool_pop_state();
        main_pool_push_state();
        load_area_banks(gCurrentArea);
        castle_mirror_room_load();
        geo_load_arena_shadow_cache();
        gMarioCurrentRoom = 0;

        if (gCurrentArea->surfaceRooms != NULL) {
            bzero(gDoorAdjacentRooms, sizeof(gDoorAdjacentRooms));
        }

        if (gCurrentArea->terrainData != NULL) {
            load_area_terrain(index, gCurrentArea->terrainData, gCurrentArea->surfaceRooms,
                              gCurrentArea->macroObjects);
        }

        if (gCurrentArea->objectSpawnInfos != NULL) {
            spawn_objects_from_info(0, gCurrentArea->objectSpawnInfos);
        }

        geo_call_global_function_nodes(&gCurrentArea->graphNode->node, GEO_CONTEXT_AREA_LOAD);
        game_render_set_area_ready(TRUE);
    }
}

void unload_area(void) {
    yoshi_credit_sign_area_exit();
    invalidate_static_wall_height_index();
    if (gCurrentArea != NULL) {
        game_render_set_area_ready(FALSE);
        unload_objects_from_area(0, gCurrentArea->index);
        geo_call_global_function_nodes(&gCurrentArea->graphNode->node, GEO_CONTEXT_AREA_UNLOAD);
        // Surviving objects must drop dynamic floors before the area pool is reclaimed.
        clear_dynamic_surface_references();

        gCurrentArea->flags = AREA_FLAG_UNLOAD;
        gCurrentArea = NULL;
        gWarpTransition.isActive = FALSE;
    }
}

void load_mario_area(void) {
    stop_sounds_in_continuous_banks();
    load_area(gMarioSpawnInfo->areaIndex);

    if (gCurrentArea != NULL && gCurrentArea->index == gMarioSpawnInfo->areaIndex) {
        gCurrentArea->flags |= AREA_FLAG_LOAD;
        spawn_objects_from_info(0, gMarioSpawnInfo);
    }
}

void unload_mario_area(void) {
    if ((gCurrentArea != NULL) && (gCurrentArea->flags & AREA_FLAG_LOAD)) {
        unload_objects_from_area(0, gMarioSpawnInfo->activeAreaIndex);

        gCurrentArea->flags &= ~AREA_FLAG_LOAD;
        if (gCurrentArea->flags == AREA_FLAG_UNLOAD) {
            unload_area();
        }
    }
}

void change_area(s32 index) {
    if (gCurrentArea == NULL || !area_is_defined(index)) {
        return;
    }
    s32 areaFlags = gCurrentArea->flags;

    if (gCurrAreaIndex != index) {
        unload_area();
        load_area(index);
        if (gCurrentArea == NULL) {
            errorf("Unable to switch to level %d area %d", gCurrLevelNum, index);
            return;
        }
        gCurrentArea->flags = areaFlags;
        gMarioObject->oActiveParticleFlags = ACTIVE_PARTICLE_NONE;
    }

    if (areaFlags & AREA_FLAG_LOAD) {
        gMarioObject->header.gfx.areaIndex = index;
        gMarioSpawnInfo->areaIndex = index;
    }
}

void area_update_objects(void) {
    gAreaUpdateCounter++;
    update_objects(0);
}

/*
 * Sets up the information needed to play a warp transition, including the
 * transition type, time in frames, and the RGB color that will fill the screen.
 */
void play_transition(s16 transType, s16 time, Color red, Color green, Color blue) {
#ifndef L3DEX2_ALONE
    gWarpTransition.isActive = TRUE;
    gWarpTransition.type = transType;
    gWarpTransition.time = time;
    gWarpTransition.pauseRendering = FALSE;

    // The lowest bit of transType determines if the transition is fading in or out.
    if (transType & WARP_TRANSITION_FADE_INTO) {
        set_warp_transition_rgb(red, green, blue);
    } else {
        red = gWarpTransRed;
        green = gWarpTransGreen;
        blue = gWarpTransBlue;
    }

    // Both solid and textured fades restart the same timer, even if a fade was interrupted.
    set_and_reset_transition_fade_timer(0);
    gWarpTransition.data.red = red;
    gWarpTransition.data.green = green;
    gWarpTransition.data.blue = blue;

    gWarpTransition.data.startTexX = SCREEN_CENTER_X;
    gWarpTransition.data.startTexY = SCREEN_CENTER_Y;
    gWarpTransition.data.endTexX = SCREEN_CENTER_X;
    gWarpTransition.data.endTexY = SCREEN_CENTER_Y;

    gWarpTransition.data.angleSpeed = DEGREES(0);

    s16 fullRadius = GFX_DIMENSIONS_FULL_RADIUS;

#ifdef POLISHED_TRANSITIONS
    switch (transType) {
        case WARP_TRANSITION_TYPE_BOWSER:
        case WARP_TRANSITION_FADE_INTO_BOWSER:
            fullRadius *= 4;
            break;

        case WARP_TRANSITION_FADE_FROM_MARIO:
        case WARP_TRANSITION_FADE_INTO_MARIO:

        case WARP_TRANSITION_FADE_FROM_STAR:
        case WARP_TRANSITION_FADE_INTO_STAR:
            fullRadius *= 1.5f;
            break;
    }
#endif

    if (transType & WARP_TRANSITION_FADE_INTO) {
        gWarpTransition.data.startTexRadius = fullRadius;
        gWarpTransition.data.endTexRadius = 0;
    } else {
        gWarpTransition.data.startTexRadius = 0;
        gWarpTransition.data.endTexRadius = fullRadius;
    }
#endif
}

/*
 * Sets up the information needed to play a warp transition, including the
 * transition type, time in frames, and the RGB color that will fill the screen.
 * The transition will play only after a number of frames specified by 'delay'
 */
void play_transition_after_delay(s16 transType, s16 time, u8 red, u8 green, u8 blue, s16 delay) {
    gWarpTransDelay = delay; // Number of frames to delay playing the transition.
    play_transition(transType, time, red, green, blue);
}

// Evaluate after drawing so the final fade-to-black frame is included.
static s32 frame_needs_gamma_dither(void) {
    if (gCurrentArea == NULL || gWarpTransition.pauseRendering) {
        // Each half of the fill word is RGBA5551. Ignore the alpha bit.
        return (gWarpTransFBSetColor & 0xFFFE) != 0;
    }
    // The title's star wipe starts completely closed. Gameplay wipes can
    // already have a visible HUD on their first frame.
    if (gCurrLevelNum == LEVEL_UNKNOWN_1 && gWarpTransition.isActive
        && gWarpTransition.type == WARP_TRANSITION_FADE_FROM_STAR && sTransitionFadeTimer == 1) {
        return (gWarpTransFBSetColor & 0xFFFE) != 0;
    }
    return TRUE;
}

void render_game(void) {
    PROFILER_GET_SNAPSHOT_TYPE(PROFILER_DELTA_COLLISION);
    if (gCastleVoidFrame) {
        gFrameGammaDither[sRenderingFramebuffer] = FALSE;
        render_text_labels();
        clear_framebuffer(0x00010001);
        if (gCastleVoidFrame >= CASTLE_VOID_MESSAGE_FRAME) {
            print_text_centered(SCREEN_WIDTH / 2, SCREEN_HEIGHT / 2 - 8, "SORRY NOTHING");
            render_text_labels_white();
        }
        gViewportOverride = NULL;
        gViewportClip = NULL;
        return;
    }
    prepare_pause_screen_blend(gViewportOverride == NULL && gViewportClip == NULL);
    if (gCurrentArea != NULL && !gWarpTransition.pauseRendering) {
        if (gCurrentArea->graphNode) {
            geo_process_root(gCurrentArea->graphNode, gViewportOverride, gViewportClip, gFBSetColor);
            render_pause_world_native(gViewportOverride == NULL && gViewportClip == NULL);
        }
#ifdef PUPPYPRINT
        bzero(gCurrEnvCol, sizeof(ColorRGBA));
#endif

        gSPViewport(gDisplayListHead++, VIRTUAL_TO_PHYSICAL(&gViewport));

        gDPSetScissor(gDisplayListHead++, G_SC_NON_INTERLACE, 0, gBorderHeight, SCREEN_WIDTH,
                      SCREEN_HEIGHT - gBorderHeight);
        render_hud();

        gDPSetScissor(gDisplayListHead++, G_SC_NON_INTERLACE, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
#ifndef INPUT_DISPLAY
        render_text_labels();
#ifdef PUPPYPRINT
        puppyprint_print_deferred();
#endif
#endif
        do_cutscene_handler();
        print_displaying_credits_entry();
        gDPSetScissor(gDisplayListHead++, G_SC_NON_INTERLACE, 0, gBorderHeight, SCREEN_WIDTH,
                      SCREEN_HEIGHT - gBorderHeight);
        gMenuOptSelectIndex = render_menus_and_dialogs();

        if (gMenuOptSelectIndex != 0) {
            gSaveOptSelectIndex = gMenuOptSelectIndex;
        }

        if (gViewportClip != NULL) {
            make_viewport_clip_rect(gViewportClip);
        } else {
            gDPSetScissor(gDisplayListHead++, G_SC_NON_INTERLACE, 0, gBorderHeight, SCREEN_WIDTH,
                          SCREEN_HEIGHT - gBorderHeight);
        }

        if (gWarpTransition.isActive) {
            if (gWarpTransDelay == 0) {
                gWarpTransition.isActive = !render_screen_transition(
                    gWarpTransition.type, gWarpTransition.time, &gWarpTransition.data);
                if (!gWarpTransition.isActive) {
                    if (gWarpTransition.type & WARP_TRANSITION_FADE_INTO) {
                        gWarpTransition.pauseRendering = TRUE;
                    } else {
                        set_warp_transition_rgb(0, 0, 0);
                    }
                }
            } else {
                gWarpTransDelay--;
            }
        }
#ifdef S2DEX_TEXT_ENGINE
        s2d_init();

        // place any custom text engine code here if not using deferred prints

        s2d_handle_deferred();
        s2d_stop();
#endif
    } else {
#ifndef INPUT_DISPLAY
        render_text_labels();
#ifdef PUPPYPRINT
        puppyprint_print_deferred();
#endif
#endif
        if (gViewportClip != NULL) {
            clear_viewport(gViewportClip, gWarpTransFBSetColor);
        } else {
            clear_framebuffer(gWarpTransFBSetColor);
        }
    }

    gFrameGammaDither[sRenderingFramebuffer] = frame_needs_gamma_dither();
    gViewportOverride = NULL;
    gViewportClip = NULL;

    profiler_update(PROFILER_TIME_GFX, profiler_get_delta(PROFILER_DELTA_COLLISION) - first);
#ifdef INPUT_DISPLAY
    prepare_debug_overlay();
#else
    profiler_print_times();
#ifdef PUPPYPRINT_DEBUG
    puppyprint_render_profiler();
#endif
#endif
    render_pause_screen_blend();
}
