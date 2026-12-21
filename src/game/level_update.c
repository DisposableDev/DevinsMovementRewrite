#include "player_stats.h"
#include "game_options.h"
#include "game_options_input.h"
#include "game_options_runtime.h"
#include "game_timing.h"
#include "game_timing_runtime.h"
#include <ultra64.h>

#include "sm64.h"
#include "seq_ids.h"
#include "segment_names.h"
#include "segment_symbols.h"
#include "memory.h"
#include "dialog_ids.h"
#include "audio/external.h"
#include "audio/load.h"
#include "engine/surface_query.h"
#include "audio/synthesis.h"
#include "audio/pause_pcm.h"
#include "debugger/assert.h"
#include "level_update.h"
#include "jrb_simpleflips.h"
#include "game_init.h"
#include "hud.h"
#include "level_update.h"
#include "main.h"
#include "engine/math_util.h"
#include "engine/graph_node.h"
#include "engine/surface_collision.h"
#include "behavior_data.h"
#include "area.h"
#include "save_file.h"
#include "sound_init.h"
#include "mario.h"
#include "geo_misc.h"
#include "interaction.h"
#include "mario_geo_switch_case_ids.h"
#include "mario_character.h"
#include "simpleflips_scream.h"
#include "camera.h"
#include "castle_lobby_finale.h"
#include "object_list_processor.h"
#include "object_platform_motion.h"
#include "ingame_menu.h"
#include "obj_behaviors.h"
#include "save_file.h"
#include "level_table.h"
#include "course_table.h"
#include "rumble_init.h"
#include "puppyprint.h"
#include "level_commands.h"
#include "segments.h"
#include "debug.h"
#include "pause_easter_egg.h"

#include "config.h"

const char *credits01[] = { "1GAME DIRECTOR", "SHIGERU MIYAMOTO" };
const char *credits02[] = { "2ASSISTANT DIRECTORS", "YOSHIAKI KOIZUMI", "TAKASHI TEZUKA" };
const char *credits03[] = { "2SYSTEM PROGRAMMERS", "YASUNARI NISHIDA", "YOSHINORI TANIMOTO" };
const char *credits04[] = { "3PROGRAMMERS", "HAJIME YAJIMA", "DAIKI IWAMOTO", "TOSHIO IWAWAKI" };

#if defined(VERSION_JP) || defined(VERSION_SH)

const char *credits05[] = { "1CAMERA PROGRAMMER", "TAKUMI KAWAGOE" };
const char *credits06[] = { "1MARIO FACE PROGRAMMER", "GILES GODDARD" };
const char *credits07[] = { "2COURSE DIRECTORS", "YOICHI YAMADA", "YASUHISA YAMAMURA" };
const char *credits08[] = { "2COURSE DESIGNERS", "KENTA USUI", "NAOKI MORI" };
const char *credits09[] = { "3COURSE DESIGNERS", "YOSHIKI HARUHANA", "MAKOTO MIYANAGA",
                            "KATSUHIKO KANNO" };
const char *credits10[] = { "1SOUND COMPOSER", "KOJI KONDO" };

// Shindou combines sound effects and sound programmer in order to make room for Mario voice and Peach
// voice
const char *credits11[] = { "4SOUND EFFECTS", "SOUND PROGRAMMER", "YOJI INAGAKI", "HIDEAKI SHIMIZU" };
const char *credits12[] = { "23D ANIMATORS", "YOSHIAKI KOIZUMI", "SATORU TAKIZAWA" };
const char *credits13[] = { "1CG DESIGNER", "MASANAO ARIMOTO" };
const char *credits14[] = { "3TECHNICAL SUPPORT", "TAKAO SAWANO", "HIROHITO YOSHIMOTO", "HIROTO YADA" };
const char *credits15[] = { "1TECHNICAL SUPPORT", "SGI. 64PROJECT STAFF" };
const char *credits16[] = { "2PROGRESS MANAGEMENT", "KIMIYOSHI FUKUI", "KEIZO KATO" };

#else // VERSION_US || VERSION_EU

// US and EU combine camera programmer and Mario face programmer...
const char *credits05[] = { "4CAMERA PROGRAMMER", "MARIO FACE PROGRAMMER", "TAKUMI KAWAGOE",
                            "GILES GODDARD" };
const char *credits06[] = { "2COURSE DIRECTORS", "YOICHI YAMADA", "YASUHISA YAMAMURA" };
const char *credits07[] = { "2COURSE DESIGNERS", "KENTA USUI", "NAOKI MORI" };
const char *credits08[] = { "3COURSE DESIGNERS", "YOSHIKI HARUHANA", "MAKOTO MIYANAGA",
                            "KATSUHIKO KANNO" };

#ifdef VERSION_US
const char *credits09[] = { "1SOUND COMPOSER", "KOJI KONDO" };
// ...as well as sound effects and sound programmer in order to make room for screen text writer, Mario
// voice, and Peach voice
const char *credits10[] = { "4SOUND EFFECTS", "SOUND PROGRAMMER", "YOJI INAGAKI", "HIDEAKI SHIMIZU" };
const char *credits11[] = { "23-D ANIMATORS", "YOSHIAKI KOIZUMI", "SATORU TAKIZAWA" };
const char *credits12[] = { "1ADDITIONAL GRAPHICS", "MASANAO ARIMOTO" };
const char *credits13[] = { "3TECHNICAL SUPPORT", "TAKAO SAWANO", "HIROHITO YOSHIMOTO", "HIROTO YADA" };
const char *credits14[] = { "1TECHNICAL SUPPORT", "SGI N64 PROJECT STAFF" };
const char *credits15[] = { "2PROGRESS MANAGEMENT", "KIMIYOSHI FUKUI", "KEIZO KATO" };
const char *credits16[] = { "5SCREEN TEXT WRITER", "TRANSLATION", "LESLIE SWAN", "MINA AKINO",
                            "HIRO YAMADA" };
#else // VERSION_EU
// ...as well as sound composer, sound effects, and sound programmer, and...
const char *credits09[] = { "7SOUND COMPOSER", "SOUND EFFECTS", "SOUND PROGRAMMER",
                            "KOJI KONDO",      "YOJI INAGAKI",  "HIDEAKI SHIMIZU" };
// ...3D animators and additional graphics in order to make room for screen text writer(s), Mario voice,
// and Peach voice
const char *credits10[] = { "63-D ANIMATORS", "ADDITIONAL GRAPHICS", "YOSHIAKI KOIZUMI",
                            "SATORU TAKIZAWA", "MASANAO ARIMOTO" };
const char *credits11[] = { "3TECHNICAL SUPPORT", "TAKAO SAWANO", "HIROHITO YOSHIMOTO", "HIROTO YADA" };
const char *credits12[] = { "1TECHNICAL SUPPORT", "SGI N64 PROJECT STAFF" };
const char *credits13[] = { "2PROGRESS MANAGEMENT", "KIMIYOSHI FUKUI", "KEIZO KATO" };
const char *credits14[] = { "5SCREEN TEXT WRITER", "ENGLISH TRANSLATION", "LESLIE SWAN", "MINA AKINO",
                            "HIRO YAMADA" };
const char *credits15[] = { "4SCREEN TEXT WRITER", "FRENCH TRANSLATION", "JULIEN BARDAKOFF",
                            "KENJI HARAGUCHI" };
const char *credits16[] = { "4SCREEN TEXT WRITER", "GERMAN TRANSLATION", "THOMAS GOERG",
                            "THOMAS SPINDLER" };
#endif

#endif

const char *credits17[] = { "4MARIO VOICE", "PEACH VOICE", "CHARLES MARTINET", "LESLIE SWAN" };

#if defined(VERSION_JP) || defined(VERSION_SH)
const char *credits18[] = { "3SPECIAL THANKS TO", "JYOHO KAIHATUBU", "ALL NINTENDO",
                            "MARIO CLUB STAFF" };
#else // VERSION_US | VERSION_EU
const char *credits18[] = { "3SPECIAL THANKS TO", "EAD STAFF", "ALL NINTENDO PERSONNEL",
                            "SUPER MARIO CLUB STAFF" };
#endif

const char *credits19[] = { "1PRODUCER", "SHIGERU MIYAMOTO" };
const char *credits20[] = { "1EXECUTIVE PRODUCER", "HIROSHI YAMAUCHI" };

struct CreditsEntry sCreditsSequence[] = {
    { LEVEL_CASTLE_GROUNDS, 1, 1, -128, { 0, 8000, 0 }, NULL },
    { LEVEL_BOB, 1, 1, 117, { 713, 3918, -3889 }, credits01 },
    { LEVEL_WF, 1, 50, 46, { 347, 5376, 326 }, credits02 },
    { LEVEL_JRB, 1, 18, 22, { 3800, -4840, 2727 }, credits03 },
    { LEVEL_CCM, 2, 34, 25, { -5464, 6656, -6575 }, credits04 },
    { LEVEL_BBH, 1, 1, 60, { 257, 1922, 2580 }, credits05 },
    { LEVEL_HMC, 1, -15, 123, { -6469, 1616, -6054 }, credits06 },
    { LEVEL_THI, 3, 17, -32, { 508, 1024, 1942 }, credits07 },
    { LEVEL_LLL, 2, 33, 124, { -73, 82, -1467 }, credits08 },
    { LEVEL_SSL, 1, 65, 98, { -5906, 1024, -2576 }, credits09 },
    { LEVEL_DDD, 1, 50, 47, { -4884, -4607, -272 }, credits10 },
    { LEVEL_SL, 1, 17, -34, { 1925, 3328, 563 }, credits11 },
    { LEVEL_WDW, 1, 33, 105, { -537, 1850, 1818 }, credits12 },
    { LEVEL_TTM, 1, 2, -33, { 2613, 313, 1074 }, credits13 },
    { LEVEL_THI, 1, 51, 54, { -2609, 512, 856 }, credits14 },
    { LEVEL_TTC, 1, 17, -72, { -1304, -71, -967 }, credits15 },
    { LEVEL_RR, 1, 33, 64, { 1565, 1024, -148 }, credits16 },
    { LEVEL_SA, 1, 1, 24, { -1050, -1330, -1559 }, credits17 },
    { LEVEL_COTMC, 1, 49, -16, { -254, 415, -6045 }, credits18 },
    { LEVEL_DDD, 2, -111, -64, { 3948, 1185, -104 }, credits19 },
    { LEVEL_CCM, 1, 33, 31, { 3169, -4607, 5240 }, credits20 },
    { LEVEL_CASTLE_GROUNDS, 1, 1, -128, { 0, 906, -1200 }, NULL },
    { LEVEL_NONE, 0, 1, 0, { 0, 0, 0 }, NULL },
};

struct MarioState gMarioStates[1];
struct HudDisplay gHudDisplay;
s16 sCurrPlayMode;
static u8 sPauseTasCodeProgress;
static s32 sTasNewBrotherStartPending;
s16 sTransitionTimer;
void (*sTransitionUpdate)(s16 *);
struct WarpDest sWarpDest;
u16 gCastleVoidFrame;
s32 gCastleMirrorLost;
s32 gCastleCarpetBroken;
static s32 sFakeLobbyDoorCaught;
struct Object *gCastleMirrorVoidDoor;
static u8 sMirrorPillars;
static s32 sMirrorSaveUnavailable;
static s32 sSecretLobbyReturnVisit;
static s32 sCastleBarrierOpen;
static u32 sCastleBarrierGeneration;
static s32 sHealOnCourseEntry;
static s16 sSpecialWarpDest;
s16 sDelayedWarpOp;
static s16 sDelayedWarpTimer;
static s16 sSourceWarpNodeId;
static s32 sDelayedWarpArg;
static s8 sTimerRunning;
s8 gNeverEnteredCastle;

// Prevent multiple 100 coin stars from spawning
u8 g100CoinStarSpawned = FALSE;

struct MarioState *gMarioState = &gMarioStates[0];
static s8 sWarpCheckpointActive;

s32 physics_lab_is_available(void) {
    return game_rdram_size() >= EXPANSION_RDRAM_SIZE;
}

/**
 * Ordinary warps and file starts without an intro can use the smaller actor banks.
 * Keep the cinematic actors for credits, intros and other entry paths.
 */
s32 lvl_select_grounds_actor_bank_phase(UNUSED s16 arg, UNUSED s32 registerValue) {
    s32 ordinaryGroundsWarp =
        (sWarpDest.levelNum == LEVEL_CASTLE_GROUNDS && sWarpDest.areaIdx == 1
         && sWarpDest.nodeId < WARP_NODE_CREDITS_MIN
         && (sWarpDest.type == WARP_TYPE_CHANGE_LEVEL || sWarpDest.type == WARP_TYPE_CHANGE_AREA
             || sWarpDest.type == WARP_TYPE_SAME_AREA));
    s32 freshFileCanUseCompactBanks = FALSE;
#ifdef PEACH_SKIP
    freshFileCanUseCompactBanks = game_rdram_size() <= BASE_RDRAM_SIZE;
#endif
    s32 ordinaryFileStart =
        (sWarpDest.type == WARP_TYPE_NOT_WARPING && gCurrLevelNum == LEVEL_CASTLE_GROUNDS
         && sWarpDest.nodeId < WARP_NODE_CREDITS_MIN && gCurrSaveFileNum > 0
         && gCurrSaveFileNum <= SAVE_FILE_D + 1
         && (freshFileCanUseCompactBanks || save_file_exists(gCurrSaveFileNum - 1))
         && !save_file_new_brother_intro_pending(gCurrSaveFileNum - 1));

    return gCurrCreditsEntry != NULL || gCurrDemoInput != NULL || gDebugLevelSelect
           || !(ordinaryGroundsWarp || ordinaryFileStart);
}

u16 level_control_timer(s32 timerOp) {
    switch (timerOp) {
        case TIMER_CONTROL_SHOW:
            gHudDisplay.flags |= HUD_DISPLAY_FLAG_TIMER;
            sTimerRunning = FALSE;
            gHudDisplay.timer = 0;
            break;

        case TIMER_CONTROL_START:
            sTimerRunning = TRUE;
            break;

        case TIMER_CONTROL_STOP:
            sTimerRunning = FALSE;
            break;

        case TIMER_CONTROL_HIDE:
            gHudDisplay.flags &= ~HUD_DISPLAY_FLAG_TIMER;
            sTimerRunning = FALSE;
            gHudDisplay.timer = 0;
            break;
    }

    return gHudDisplay.timer;
}

s32 level_is_ending(void) {
    return gCurrLevelNum == LEVEL_ENDING || gMarioState->action == ACT_END_PEACH_CUTSCENE;
}

s32 castle_secret_lobby_active(void) {
    return gCurrLevelNum == LEVEL_CASTLE && gCurrAreaIndex == 4;
}

// Check actual saved stars before debug eligibility; debug never supplies missing stars here.
s32 castle_secret_lobby_rejection_dialog(void) {
    if (!castle_secret_lobby_active()) {
        return -1;
    }
    if (save_file_get_saved_star_count(gCurrSaveFileNum - 1) < CASTLE_ROOF_COMPLETION_STARS) {
        return DIALOG_CASTLE_LOBBY_UNEARNED_ENDING;
    }
#if defined(UNLOCK_ALL) || defined(COMPLETE_SAVE_FILE)
    return DIALOG_CASTLE_LOBBY_DEBUG_STARS;
#else
    return game_options_secrets_blocked() ? DIALOG_CASTLE_LOBBY_DEBUG_STARS : -1;
#endif
}

s32 castle_secret_lobby_return_visit(void) {
    return castle_secret_lobby_active() && sSecretLobbyReturnVisit;
}

static s32 secret_lobby_music_muted(void) {
    return castle_secret_lobby_rejection_dialog() >= 0 || castle_secret_lobby_return_visit();
}

u32 pressed_pause(void) {
    if (jrb_simpleflips_exit_locked() || castle_secret_lobby_active()) {
        return FALSE;
    }

    u32 dialogActive = get_dialog_id() >= 0;
    u32 intangible =
        (gMarioState->action & ACT_FLAG_INTANGIBLE) != 0 && gMarioState->action != ACT_DEBUG_FREE_MOVE;
    u32 zeroHealth = gMarioState->health == 0;

#ifdef PUPPYPRINT_DEBUG
    if (puppyprint_pauses_gameplay()) {
        return FALSE;
    }
#endif

    if ((!intangible || zeroHealth || level_is_ending()) && !dialogActive && !gWarpTransition.isActive
        && (sDelayedWarpOp == WARP_OP_NONE || (zeroHealth && sDelayedWarpOp == WARP_OP_DEATH))
        && (gPlayer1Controller->buttonPressed & START_BUTTON)) {
        return TRUE;
    }

    return FALSE;
}

void set_play_mode(s16 playMode) {
    if (sCurrPlayMode == PLAY_MODE_PAUSED && playMode != PLAY_MODE_PAUSED) {
        game_options_save(game_options_active_file());
    }
    sPauseTasCodeProgress = 0;
#ifdef REONUCAM
    if (playMode != PLAY_MODE_NORMAL) {
        reonucam_reset_r_tap();
    }
#endif
    sCurrPlayMode = playMode;
    if (playMode == PLAY_MODE_PAUSED) {
        pause_easter_egg_begin();
    } else {
        pause_easter_egg_end();
    }
}

void warp_special(s32 arg) {
    if (jrb_simpleflips_exit_locked()
        && !(jrb_simpleflips_is_game_over() && arg == WARP_SPECIAL_MARIO_HEAD_DIZZY)) {
        return;
    }
    set_play_mode(PLAY_MODE_CHANGE_LEVEL);
    sSpecialWarpDest = arg;
}

void fade_into_special_warp(u32 arg, u32 color) {
    if (jrb_simpleflips_exit_locked()) {
        return;
    }
    if (color != 0) {
        color = 0xFF;
    }

    fadeout_music(190);
    play_transition(WARP_TRANSITION_FADE_INTO_COLOR, 0x10, color, color, color);
    level_set_transition(30, NULL);

    warp_special(arg);
}

void load_level_init_text(UNUSED u32 arg) {
#ifndef DEBUG
    s32 gotAchievement;
    u32 dialogID = gCurrentArea->dialog[arg];

    switch (dialogID) {
        case DIALOG_129:
            gotAchievement = save_file_get_flags() & SAVE_FLAG_HAVE_VANISH_CAP;
            break;

        case DIALOG_130:
            gotAchievement = save_file_get_flags() & SAVE_FLAG_HAVE_METAL_CAP;
            break;

        case DIALOG_131:
            gotAchievement = save_file_get_flags() & SAVE_FLAG_HAVE_WING_CAP;
            break;

        case (u8) DIALOG_NONE: // 255, cast value to u8 to match (-1)
            gotAchievement = TRUE;
            break;

        default:
            gotAchievement =
                save_file_get_star_flags(gCurrSaveFileNum - 1, COURSE_NUM_TO_INDEX(gCurrCourseNum));
            break;
    }

    if (!gotAchievement) {
        level_set_transition(-1, NULL);
        create_dialog_box(dialogID);
    }
#endif
}

void init_door_warp(struct SpawnInfo *spawnInfo, u32 warpDestFlags) {
    if (warpDestFlags & WARP_FLAG_DOOR_FLIP_MARIO) {
        spawnInfo->startAngle[1] += 0x8000;
    }

    spawnInfo->startPos[0] += 300.0f * sins(spawnInfo->startAngle[1]);
    spawnInfo->startPos[2] += 300.0f * coss(spawnInfo->startAngle[1]);
}

void set_mario_initial_cap_powerup(struct MarioState *m) {
    u32 capCourseIndex = gCurrCourseNum - COURSE_CAP_COURSES;

    switch (capCourseIndex) {
        case COURSE_COTMC - COURSE_CAP_COURSES:
            mario_add_cap_power(m, MARIO_METAL_CAP | MARIO_CAP_ON_HEAD);
            m->capTimer = 600;
            break;

        case COURSE_TOTWC - COURSE_CAP_COURSES:
            mario_add_cap_power(m, MARIO_WING_CAP | MARIO_CAP_ON_HEAD);
            m->capTimer = 1200;
            break;

        case COURSE_VCUTM - COURSE_CAP_COURSES:
            mario_add_cap_power(m, MARIO_VANISH_CAP | MARIO_CAP_ON_HEAD);
            m->capTimer = 600;
            break;
        default:
            return;
    }

    // init_mario may already have spawned the lost hat before this course grant.
    if (!(m->flags & MARIO_NORMAL_CAP)) {
        mario_restore_normal_cap(m, NULL);
        m->capPickupLockFrames = 0;
        m->capPickupLockStartFrame = 0;
    }
}

void set_mario_initial_action(struct MarioState *m, u32 spawnType, u32 actionArg) {
    switch (spawnType) {
        case MARIO_SPAWN_DOOR_WARP:
            set_mario_action(m, ACT_WARP_DOOR_SPAWN, actionArg);
            break;
        case MARIO_SPAWN_IDLE:
            set_mario_action(m, ACT_IDLE, 0);
            break;
        case MARIO_SPAWN_PIPE:
            set_mario_action(m, ACT_EMERGE_FROM_PIPE, 0);
            break;
        case MARIO_SPAWN_TELEPORT:
            set_mario_action(m, ACT_TELEPORT_FADE_IN, 0);
            break;
        case MARIO_SPAWN_INSTANT_ACTIVE:
            set_mario_action(m, ACT_IDLE, 0);
            break;
        case MARIO_SPAWN_AIRBORNE:
            set_mario_action(m, ACT_SPAWN_NO_SPIN_AIRBORNE,
                             actionArg & WARP_FLAG_CASTLE_STAIRS_PAINTING);
            break;
        case MARIO_SPAWN_HARD_AIR_KNOCKBACK:
            set_mario_action(m, ACT_HARD_BACKWARD_AIR_KB, 0);
            break;
        case MARIO_SPAWN_SPIN_AIRBORNE_CIRCLE:
            set_mario_action(m, ACT_SPAWN_SPIN_AIRBORNE, 0);
            break;
        case MARIO_SPAWN_DEATH:
            set_mario_action(m, ACT_FALLING_DEATH_EXIT, 0);
            break;
        case MARIO_SPAWN_SPIN_AIRBORNE:
            set_mario_action(m, ACT_SPAWN_SPIN_AIRBORNE, 0);
            break;
        case MARIO_SPAWN_FLYING:
            set_mario_action(m, ACT_FLYING, 2);
            break;
        case MARIO_SPAWN_SWIMMING:
            set_mario_action(m, ACT_WATER_IDLE, 1);
            break;
        case MARIO_SPAWN_PAINTING_STAR_COLLECT:
            set_mario_action(m, ACT_EXIT_AIRBORNE, 0);
            break;
        case MARIO_SPAWN_PAINTING_DEATH:
            set_mario_action(m, ACT_DEATH_EXIT, 0);
            break;
        case MARIO_SPAWN_AIRBORNE_STAR_COLLECT:
            set_mario_action(m, ACT_FALLING_EXIT_AIRBORNE, 0);
            break;
        case MARIO_SPAWN_AIRBORNE_DEATH:
            set_mario_action(m, ACT_UNUSED_DEATH_EXIT, 0);
            break;
        case MARIO_SPAWN_LAUNCH_STAR_COLLECT:
            set_mario_action(m, ACT_SPECIAL_EXIT_AIRBORNE, 0);
            break;
        case MARIO_SPAWN_LAUNCH_DEATH:
            set_mario_action(m, ACT_SPECIAL_DEATH_EXIT, 0);
            break;
    }

#ifdef PREVENT_DEATH_LOOP
    if (m->isDead) {
        m->health = MARIO_HEALTH_MAX;
        m->isDead = FALSE;
    }
#endif

    set_mario_initial_cap_powerup(m);
}

static void protect_mario_from_entry_fall(void) {
    if (gCurrDemoInput == NULL && gMarioState->pos[1] > gMarioState->floorHeight) {
        gMarioState->spawnFallProtection = MARIO_SPAWN_FALL_PROTECTION_ACTIVE;
    }
}

void init_mario_after_warp(void) {
    struct Object *object = get_destination_warp_object(sWarpDest.nodeId);
    assertf(object, "No dest warp object found for: 0x%02X", sWarpDest.nodeId);

    u32 marioSpawnType = get_mario_spawn_type(object);
    // The clock exit uses the painting position without a star or save dialog.
    if (sWarpDest.arg == WARP_FLAG_EXIT_COURSE && marioSpawnType == MARIO_SPAWN_PAINTING_STAR_COLLECT) {
        marioSpawnType = MARIO_SPAWN_AIRBORNE;
    }

    if (gMarioState->action != ACT_UNINITIALIZED) {
        gPlayerSpawnInfos[0].startPos[0] = (s16) object->oPosX;
        gPlayerSpawnInfos[0].startPos[1] = (s16) object->oPosY;
        gPlayerSpawnInfos[0].startPos[2] = (s16) object->oPosZ;

        gPlayerSpawnInfos[0].startAngle[0] = 0;
        gPlayerSpawnInfos[0].startAngle[1] = object->oMoveAngleYaw;
        gPlayerSpawnInfos[0].startAngle[2] = 0;

        struct Surface *floor;
        gMarioState->lastSafePos[0] = object->oPosX;
        gMarioState->lastSafePos[1] = find_floor(object->oPosX, object->oPosY, object->oPosZ, &floor);
        gMarioState->lastSafePos[2] = object->oPosZ;

        if (marioSpawnType == MARIO_SPAWN_DOOR_WARP) {
            init_door_warp(&gPlayerSpawnInfos[0], sWarpDest.arg);
        }

        if (sWarpDest.type == WARP_TYPE_CHANGE_LEVEL || sWarpDest.type == WARP_TYPE_CHANGE_AREA) {
            gPlayerSpawnInfos[0].areaIndex = sWarpDest.areaIdx;
            load_mario_area();
        }

        init_mario();
        if (jrb_simpleflips_room_active()) {
            jrb_simpleflips_restore_cap(gMarioState);
            save_file_mark_simpleflips_encounter();
        }
        if (sHealOnCourseEntry || jrb_simpleflips_room_active()) {
            gMarioState->health = MARIO_HEALTH_MAX;
            gMarioState->hurtCounter = 0;
            gMarioState->wallBlastHurtTicks = 0;
            gMarioState->healCounter = 0;
            gMarioState->respawnHealCounter = 0;
            mario_reset_health_regeneration(gMarioState);
        }
        if (sWarpDest.type == WARP_TYPE_CHANGE_LEVEL) {
            protect_mario_from_entry_fall();
        }
        set_mario_initial_action(gMarioState, marioSpawnType, sWarpDest.arg);

        gMarioState->interactObj = object;
        gMarioState->usedObj = object;
    }

    reset_camera(gCurrentArea->camera);
    sHealOnCourseEntry = FALSE;
    sWarpDest.type = WARP_TYPE_NOT_WARPING;
    sDelayedWarpOp = WARP_OP_NONE;

    if (!(gCurrLevelNum == LEVEL_CASTLE
          && (gCurrAreaIndex == CASTLE_MIRROR_VOID_AREA || gCurrAreaIndex == CASTLE_FAKE_LOBBY_AREA))
        && sWarpDest.arg != WARP_FLAG_VOID_RETURN
        && sWarpDest.arg != WARP_FLAG_CASTLE_STAIRS_PAINTING) {
        switch (marioSpawnType) {
            case MARIO_SPAWN_DOOR_WARP:
            case MARIO_SPAWN_SPIN_AIRBORNE_CIRCLE:
                play_transition(WARP_TRANSITION_FADE_FROM_CIRCLE, 0x10, 0x00, 0x00, 0x00);
                break;
            case MARIO_SPAWN_TELEPORT:
                play_transition(WARP_TRANSITION_FADE_FROM_COLOR, 0x14, 0xFF, 0xFF, 0xFF);
                break;
            case MARIO_SPAWN_SPIN_AIRBORNE:
                play_transition(WARP_TRANSITION_FADE_FROM_COLOR, 0x1A, 0xFF, 0xFF, 0xFF);
                break;
            case MARIO_SPAWN_FADE_FROM_BLACK:
                play_transition(WARP_TRANSITION_FADE_FROM_COLOR, 0x10, 0x00, 0x00, 0x00);
                break;
            default:
                play_transition(WARP_TRANSITION_FADE_FROM_STAR, 0x10, 0x00, 0x00, 0x00);
                break;
        }
    }

    if (gCurrDemoInput == NULL) {
#ifdef BETTER_REVERB
        gBetterReverbPresetValue = gCurrentArea->betterReverbPreset;
#endif
        s32 muted = secret_lobby_music_muted();
        if (gCurrLevelNum == LEVEL_CASTLE && gCurrAreaIndex == CASTLE_MIRROR_VOID_AREA) {
            fadeout_music(1);
        } else if (muted) {
            init_area_without_music(gCurrentArea->musicParam);
        } else {
            set_background_music(gCurrentArea->musicParam, gCurrentArea->musicParam2, 0);
        }

        u32 capFlags = muted ? 0 : gMarioState->flags;
        if (capFlags & MARIO_VANISH_CAP) {
            play_cap_music(SEQUENCE_ARGS(4, SEQ_EVENT_POWERUP));
        } else {
            if (capFlags & MARIO_METAL_CAP) {
                play_cap_music(SEQUENCE_ARGS(4, SEQ_EVENT_METAL_CAP));
            }
            if (capFlags & MARIO_WING_CAP) {
                play_cap_music(SEQUENCE_ARGS(4, SEQ_EVENT_POWERUP));
            }
        }

#ifdef ENABLE_VANILLA_LEVEL_SPECIFIC_CHECKS
        if (gCurrLevelNum == LEVEL_BOB
            && get_current_background_music() != SEQUENCE_ARGS(4, SEQ_LEVEL_SLIDE) && sTimerRunning) {
            play_music(SEQ_PLAYER_LEVEL, SEQUENCE_ARGS(4, SEQ_LEVEL_SLIDE), 0);
        }

        if (sWarpDest.levelNum == LEVEL_CASTLE && sWarpDest.areaIdx == 1 && (sWarpDest.nodeId == 32)) {
            play_sound(SOUND_MENU_MARIO_CASTLE_WARP, gGlobalSoundSource);
        }

        if (sWarpDest.levelNum == LEVEL_CASTLE_GROUNDS && sWarpDest.areaIdx == 1
            && (sWarpDest.nodeId == 7 || sWarpDest.nodeId == 10 || sWarpDest.nodeId == 20
                || sWarpDest.nodeId == 30)) {
            play_sound(SOUND_MENU_MARIO_CASTLE_WARP, gGlobalSoundSource);
        }
#endif
#ifndef DISABLE_EXIT_COURSE
        if (sWarpDest.arg == WARP_FLAG_EXIT_COURSE) {
            play_sound(SOUND_MENU_MARIO_CASTLE_WARP, gGlobalSoundSource);
        }
#endif
    }
#ifdef PUPPYPRINT_DEBUG
    gPuppyWarp = 0;
    gLastWarpID = sWarpDest.nodeId;
    gPuppyWarpArea = 0;
#endif
}

// used for warps inside one level
void warp_area(void) {
    if (sWarpDest.type != WARP_TYPE_NOT_WARPING) {
        if (sWarpDest.type == WARP_TYPE_CHANGE_AREA) {
            level_control_timer(TIMER_CONTROL_HIDE);
            unload_mario_area();
            load_area(sWarpDest.areaIdx);
        }

        init_mario_after_warp();
    }
}

// used for warps between levels
void warp_level(void) {
    gCurrLevelNum = sWarpDest.levelNum;

    level_control_timer(TIMER_CONTROL_HIDE);

    load_area(sWarpDest.areaIdx);
    init_mario_after_warp();
}

void warp_credits(void) {
    s32 marioAction = ACT_UNINITIALIZED;

    switch (sWarpDest.nodeId) {
        case WARP_NODE_CREDITS_START:
            marioAction = ACT_END_PEACH_CUTSCENE;
            break;

        case WARP_NODE_CREDITS_NEXT:
            sEndCutsceneVp.vp.vscale[0] = 640;
            sEndCutsceneVp.vp.vscale[1] = 360;
            sEndCutsceneVp.vp.vtrans[0] = 640;
            sEndCutsceneVp.vp.vtrans[1] = 480;
            marioAction = ACT_CREDITS_CUTSCENE;
            break;

        case WARP_NODE_CREDITS_END:
            marioAction = ACT_END_WAVING_CUTSCENE;
            break;
    }

    gCurrLevelNum = sWarpDest.levelNum;

    load_area(sWarpDest.areaIdx);

    vec3s_set(gPlayerSpawnInfos[0].startPos, gCurrCreditsEntry->marioPos[0],
              gCurrCreditsEntry->marioPos[1], gCurrCreditsEntry->marioPos[2]);

    vec3s_set(gPlayerSpawnInfos[0].startAngle, 0, 0x100 * gCurrCreditsEntry->marioAngle, 0);

    gPlayerSpawnInfos[0].areaIndex = sWarpDest.areaIdx;

    load_mario_area();
    init_mario();

    set_mario_action(gMarioState, marioAction, 0);

    reset_camera(gCurrentArea->camera);

    sWarpDest.type = WARP_TYPE_NOT_WARPING;
    sDelayedWarpOp = WARP_OP_NONE;

    play_transition(WARP_TRANSITION_FADE_FROM_COLOR, 0x14, 0x00, 0x00, 0x00);

    if (gCurrCreditsEntry == NULL || gCurrCreditsEntry == sCreditsSequence) {
#ifdef BETTER_REVERB
        gBetterReverbPresetValue = gCurrentArea->betterReverbPreset;
#endif
        if (secret_lobby_music_muted()) {
            init_area_without_music(gCurrentArea->musicParam);
        } else {
            set_background_music(gCurrentArea->musicParam, gCurrentArea->musicParam2, 0);
        }
    }
}

static void move_owned_object_through_instant_warp(struct Object *obj, const struct InstantWarp *warp) {
    if (obj == NULL) {
        return;
    }

    obj->header.gfx.areaIndex = warp->area;
    obj->header.gfx.activeAreaIndex = warp->area;
    vec3f_add(&obj->oPosVec, warp->displacement);
    vec3f_add(&obj->oHomeVec, warp->displacement);
    vec3f_add(obj->header.gfx.pos, warp->displacement);
    if (warp->area != gCurrAreaIndex) {
        // Source-area geometry and support history disappear during change_area.
        obj->oFloor = NULL;
        obj->oFloorHeight = FLOOR_LOWER_LIMIT_MISC;
        obj->oFloorType = SURFACE_DEFAULT;
        obj->oMoveFlags = 0;
        obj->platform = NULL;
        object_platform_motion_reset(obj);
    }
}

static void move_owned_objects_through_instant_warp(const struct InstantWarp *warp) {
    struct Object *held = gMarioState->heldObj;
    struct Object *ridden = gMarioState->riddenObj;

    move_owned_object_through_instant_warp(held, warp);
    if (held != NULL) {
        // A throw/drop can run before the destination's first hand transform renders.
        vec3f_add(gMarioState->marioBodyState->heldObjLastPosition, warp->displacement);
        if (held->behavior == segmented_to_virtual(bhvChuckya)) {
            struct ObjectNode *list = &gObjectLists[OBJ_LIST_GENACTOR];
            for (struct ObjectNode *node = list->next; node != list; node = node->next) {
                struct Object *child = (struct Object *) node;
                if (child->parentObj == held && child->activeFlags != ACTIVE_FLAG_DEACTIVATED
                    && child->behavior == segmented_to_virtual(bhvChuckyaAnchorMario)) {
                    move_owned_object_through_instant_warp(child, warp);
                }
            }
        }
    }
    if (ridden != held) {
        move_owned_object_through_instant_warp(ridden, warp);
    }
    if (ridden != NULL && warp->area != gCurrAreaIndex
        && (ridden->behavior == segmented_to_virtual(bhvKoopaShell)
            || ridden->behavior == segmented_to_virtual(bhvKoopaShellUnderwater))
        && ridden->parentObj != NULL
        && ridden->parentObj->header.gfx.activeAreaIndex == gCurrAreaIndex) {
        // A riding shell no longer needs the source box's idle-expiry ownership.
        ridden->parentObj = gMarioObject;
    }
}

#ifdef ENABLE_VANILLA_LEVEL_SPECIFIC_CHECKS
static s32 castle_stairs_unlocked(void) {
#ifdef UNLOCK_ALL
    return TRUE;
#else
    return save_file_get_total_star_count(gCurrSaveFileNum - 1, COURSE_MIN - 1, COURSE_MAX - 1) >= 70;
#endif
}
#endif

void check_instant_warp(void) {
    s16 cameraAngle;
    struct Surface *floor;

#ifdef ENABLE_VANILLA_LEVEL_SPECIFIC_CHECKS
    if (gCurrLevelNum == LEVEL_CASTLE && castle_stairs_unlocked()) {
        return;
    }
#endif // ENABLE_VANILLA_LEVEL_SPECIFIC_CHECKS

    if (gCurrentArea != NULL && (floor = gMarioState->floor) != NULL) {
        s32 index = floor->type - SURFACE_INSTANT_WARP_1B;
        if (index >= INSTANT_WARP_INDEX_START && index < INSTANT_WARP_INDEX_STOP
            && gCurrentArea->instantWarps != NULL) {
            struct InstantWarp *warp = &gCurrentArea->instantWarps[index];

            if (warp->id != 0 && area_is_defined(warp->area)) {
                player_stats_reset_movement();
                move_owned_objects_through_instant_warp(warp);
                gMarioState->pos[0] += warp->displacement[0];
                gMarioState->pos[1] += warp->displacement[1];
                gMarioState->pos[2] += warp->displacement[2];

                gMarioState->marioObj->oPosX = gMarioState->pos[0];
                gMarioState->marioObj->oPosY = gMarioState->pos[1];
                gMarioState->marioObj->oPosZ = gMarioState->pos[2];

                // Fix instant warp offset not working when warping across different areas
                gMarioObject->header.gfx.pos[0] = gMarioState->pos[0];
                gMarioObject->header.gfx.pos[1] = gMarioState->pos[1];
                gMarioObject->header.gfx.pos[2] = gMarioState->pos[2];

                cameraAngle = gMarioState->area->camera->yaw;
                s32 changingArea = warp->area != gCurrAreaIndex;
                if (changingArea) {
                    vec3f_copy(gMarioState->capRecoverySpawn, gMarioState->pos);
                }

                change_area(warp->area);
                gMarioState->area = gCurrentArea;
                if (changingArea) {
                    mario_restore_normal_cap_in_current_area();
                }

                warp_camera(warp->displacement[0], warp->displacement[1], warp->displacement[2]);

                gMarioState->area->camera->yaw = cameraAngle;
            }
        }
    }
}

s16 music_unchanged_through_warp(s16 arg) {
    struct ObjectWarpNode *warpNode = area_get_warp_node(arg);
    assertf(warpNode, "No source warp node found for: 0x%02X", (u8) arg);

    if (warpNode == NULL) {
        return FALSE;
    }

    // gAreas describes only the current level. A different level can reuse
    // the same area index or name a slot that is not loaded here.
    s16 levelNum = warpNode->node.destLevel & 0x7F;
    s16 destArea = warpNode->node.destArea;
    if (levelNum != gCurrLevelNum || !area_is_defined(destArea)) {
        return FALSE;
    }

    u32 music = get_current_background_music();
#ifdef ENABLE_VANILLA_LEVEL_SPECIFIC_CHECKS
    if (levelNum == LEVEL_BOB && destArea == gCurrAreaIndex) {
        return music != SEQUENCE_ARGS(4, SEQ_EVENT_POWERUP | SEQ_VARIATION)
               && music != SEQUENCE_ARGS(4, SEQ_EVENT_POWERUP);
    }
#endif
    const struct Area *dest = &gAreas[destArea];
#ifdef BETTER_REVERB
    if (dest->betterReverbPreset != gCurrentArea->betterReverbPreset) {
        return FALSE;
    }
#endif
    return dest->musicParam == gCurrentArea->musicParam
           && dest->musicParam2 == gCurrentArea->musicParam2 && music == dest->musicParam2;
}

/**
 * Set the current warp type and destination level/area/node.
 */
void initiate_warp(s16 destLevel, s16 destArea, s16 destWarpNode, s32 warpFlags) {
    if (jrb_simpleflips_exit_locked()) {
        return;
    }
    if (destLevel == LEVEL_PHYSICS_LAB && !physics_lab_is_available()) {
        destLevel = LEVEL_CASTLE_GROUNDS;
        destArea = 1;
        destWarpNode = 0x32;
        warpFlags = WARP_FLAG_EXIT_COURSE;
    }
    player_stats_warp(destLevel, (warpFlags & WARP_FLAG_EXIT_COURSE) != 0);
    game_timing_warp(destLevel, (warpFlags & WARP_FLAG_EXIT_COURSE) != 0);
    s32 refillEntry = gCurrLevelNum == LEVEL_CASTLE || gCurrLevelNum == LEVEL_CASTLE_COURTYARD
                      || gCurrLevelNum == LEVEL_CASTLE_GROUNDS;
    s32 debugEntry = FALSE;
#ifdef PUPPYPRINT_DEBUG
    debugEntry = gPuppyWarp != 0 && gPuppyWarp == destLevel;
#endif
    sHealOnCourseEntry = (refillEntry || debugEntry) && destLevel >= LEVEL_MIN && destLevel <= LEVEL_MAX
                         && (debugEntry || gLevelToCourseNumTable[destLevel - 1] != COURSE_NONE)
                         && destWarpNode < WARP_NODE_CREDITS_MIN && gCurrDemoInput == NULL
                         && gCurrCreditsEntry == NULL;
    if (destWarpNode >= WARP_NODE_CREDITS_MIN) {
        sWarpDest.type = WARP_TYPE_CHANGE_LEVEL;
    } else if (warpFlags == WARP_FLAG_EXIT_COURSE) {
        sWarpDest.type = WARP_TYPE_CHANGE_LEVEL;
#ifdef PUPPYPRINT_DEBUG
    } else if (gPuppyWarp != 0 && gPuppyWarp == destLevel) {
        // Reload even the current level so debug entrance validation always runs.
        sWarpDest.type = WARP_TYPE_CHANGE_LEVEL;
#endif
    } else if (destLevel != gCurrLevelNum) {
        sWarpDest.type = WARP_TYPE_CHANGE_LEVEL;
    } else if (destArea != gCurrentArea->index) {
        sWarpDest.type = WARP_TYPE_CHANGE_AREA;
    } else {
        sWarpDest.type = WARP_TYPE_SAME_AREA;
    }

    sWarpDest.levelNum = destLevel;
    sWarpDest.areaIdx = destArea;
    sWarpDest.nodeId = destWarpNode;
    sWarpDest.arg = warpFlags;
}

// From Surface 0xD3 to 0xFC
#define PAINTING_WARP_INDEX_START 0x00 // Value greater than or equal to Surface 0xD3
#define PAINTING_WARP_INDEX_FA 0x2A    // THI Huge Painting index left
#define PAINTING_WARP_INDEX_END 0x2D   // Value less than Surface 0xFD

// Use Mario's torso, as at the stairs portrait. The warp floors extend
// behind the wall and alone cannot distinguish jumping above or below it.
s32 castle_snow_panel_contains(f32 x, f32 y) {
    f32 torso = y + 80.0f;
    return x >= CASTLE_SNOW_LEFT && x <= CASTLE_SNOW_RIGHT && torso >= CASTLE_SNOW_BOTTOM
           && torso <= CASTLE_SNOW_TOP;
}

/**
 * Check if Mario is above and close to a painting warp floor, and return the
 * corresponding warp node.
 */
struct WarpNode *get_painting_warp_node(void) {
    struct WarpNode *warpNode = NULL;
    s32 paintingIndex = gMarioState->floor->type - SURFACE_PAINTING_WARP_D3;

    if (castle_secret_glass_warp_ready()) {
        // Slots 0-2 belong to the rooftop Physics Lab portrait.
        return &gCurrentArea->paintingWarpNodes[3];
    }

    if (paintingIndex >= PAINTING_WARP_INDEX_START && paintingIndex < PAINTING_WARP_INDEX_END) {
        if (paintingIndex < PAINTING_WARP_INDEX_FA
            || gMarioState->pos[1] - gMarioState->floorHeight < 80.0f) {
            warpNode = &gCurrentArea->paintingWarpNodes[paintingIndex];
            if (gCastleMirrorLost && (warpNode->destLevel & 0x7F) == LEVEL_SL
                && !castle_snow_panel_contains(gMarioState->pos[0], gMarioState->pos[1])) {
                return NULL;
            }
            if (warpNode->id != 0 && (warpNode->destLevel & 0x7F) == LEVEL_PHYSICS_LAB
                && !physics_lab_is_available()) {
                return NULL;
            }
        }
    }

    return warpNode;
}

#ifdef ENABLE_VANILLA_LEVEL_SPECIFIC_CHECKS
// The right portrait is at Z 3711, ten units in front of the solid wall.
#define CASTLE_STAIRS_PAINTING_DEPTH 3716.0f

static s32 castle_stairs_painting_ready(const struct MarioState *m) {
    return gCurrLevelNum == LEVEL_CASTLE && gCurrAreaIndex == 2
           && (m->action & (ACT_FLAG_AIR | ACT_FLAG_INTANGIBLE)) == ACT_FLAG_AIR
           && sDelayedWarpOp == WARP_OP_NONE && sWarpDest.type == WARP_TYPE_NOT_WARPING
           && !gWarpTransition.isActive && sTransitionTimer == 0 && castle_stairs_unlocked()
           && !game_options_secrets_blocked();
}

static s32 castle_stairs_painting_contains(const Vec3f pos) {
    // Keep the center slightly inside the frame. The +80 sample is the torso.
    return pos[0] >= -650.0f && pos[0] <= -475.0f && pos[1] + 80.0f >= 3292.0f
           && pos[1] + 80.0f <= 3467.0f;
}

s32 castle_stairs_painting_step(const struct MarioState *m, Vec3f nextPos) {
    if (gCurrLevelNum != LEVEL_CASTLE || gCurrAreaIndex != 2 || m->pos[2] < 3600.0f
        || m->pos[2] > CASTLE_STAIRS_PAINTING_DEPTH || nextPos[2] < 3661.0f
        || !castle_stairs_painting_contains(m->pos) || !castle_stairs_painting_ready(m)) {
        return FALSE;
    }
    // Once the torso is inside, retain that position through remaining substeps.
    if (m->pos[2] == CASTLE_STAIRS_PAINTING_DEPTH) {
        vec3f_copy(nextPos, m->pos);
        return TRUE;
    }
    if (nextPos[2] <= m->pos[2] || !castle_stairs_painting_contains(nextPos)) {
        return FALSE;
    }
    // Allow only the approach corridor, never movement through the masonry.
    if (nextPos[2] > CASTLE_STAIRS_PAINTING_DEPTH) {
        f32 fraction = (CASTLE_STAIRS_PAINTING_DEPTH - m->pos[2]) / (nextPos[2] - m->pos[2]);
        nextPos[0] = m->pos[0] + (nextPos[0] - m->pos[0]) * fraction;
        nextPos[1] = m->pos[1] + (nextPos[1] - m->pos[1]) * fraction;
        nextPos[2] = CASTLE_STAIRS_PAINTING_DEPTH;
    }
    return TRUE;
}

static s32 try_castle_stairs_painting_warp(const struct MarioState *m) {
    if (m->pos[2] != CASTLE_STAIRS_PAINTING_DEPTH || !castle_stairs_painting_contains(m->pos)
        || !castle_stairs_painting_ready(m)) {
        return FALSE;
    }
    // Stay in the same castle area and keep the current music playing.
    initiate_warp(LEVEL_CASTLE, 2, 0x0C, WARP_FLAG_CASTLE_STAIRS_PAINTING);
    return TRUE;
}
#endif

static void update_warp_transition(UNUSED s16 *timer) {
    basic_update();
}

// Check whether Mario has entered a painting and initiate its warp.
void initiate_painting_warp(void) {
#ifdef ENABLE_VANILLA_LEVEL_SPECIFIC_CHECKS
    if (try_castle_stairs_painting_warp(gMarioState)) {
        return;
    }
#endif
    if (gCurrentArea->paintingWarpNodes != NULL && gMarioState->floor != NULL) {
        struct WarpNode warpNode;
        struct WarpNode *pWarpNode = get_painting_warp_node();

        if (pWarpNode != NULL) {
            if (gMarioState->action & ACT_FLAG_INTANGIBLE) {
                play_painting_eject_sound();
            } else if (pWarpNode->id != 0) {
                warpNode = *pWarpNode;

                if (!(warpNode.destLevel & WARP_NO_CHECKPOINT)) {
                    sWarpCheckpointActive = check_warp_checkpoint(&warpNode);
                }

                initiate_warp(warpNode.destLevel & 0x7F, warpNode.destArea, warpNode.destNode,
                              WARP_FLAGS_NONE);
                check_if_should_set_warp_checkpoint(&warpNode);

                play_transition_after_delay(WARP_TRANSITION_FADE_INTO_COLOR, 30, 255, 255, 255, 45);
                level_set_transition(74, update_warp_transition);

                set_mario_action(gMarioState, ACT_DISAPPEARED, 0);

                gMarioState->marioObj->header.gfx.node.flags &= ~GRAPH_RENDER_ACTIVE;

                play_sound(SOUND_MENU_STAR_SOUND, gGlobalSoundSource);
                fadeout_music(398);

                queue_rumble_data(80, 70);
                queue_rumble_decay(1);
            }
        }
    }
}

/**
 * If there is not already a delayed warp, schedule one. The source node is
 * based on the warp operation and sometimes Mario's used object.
 * Return the time left until the delayed warp is initiated.
 */
s16 level_trigger_warp(struct MarioState *m, s32 warpOp) {
    s32 fadeMusic = TRUE;

    if (jrb_simpleflips_exit_locked() && !(jrb_simpleflips_is_game_over() && warpOp == WARP_OP_DEATH)) {
        return 0;
    }
    if (sDelayedWarpOp == WARP_OP_NONE) {
        m->invincTimer = -1;
        sDelayedWarpArg = WARP_FLAGS_NONE;
        sDelayedWarpOp = warpOp;

        switch (warpOp) {
            case WARP_OP_DEMO_NEXT:
            case WARP_OP_DEMO_END:
                sDelayedWarpTimer = 20;
                sSourceWarpNodeId = WARP_NODE_DEFAULT;
                gSavedCourseNum = COURSE_NONE;
                fadeMusic = FALSE;
                play_transition(WARP_TRANSITION_FADE_INTO_STAR, sDelayedWarpTimer, 0x00, 0x00, 0x00);
                break;

            case WARP_OP_CREDITS_END:
                sDelayedWarpTimer = 60;
                sSourceWarpNodeId = WARP_NODE_DEFAULT;
                fadeMusic = FALSE;
                gSavedCourseNum = COURSE_NONE;
                play_transition(WARP_TRANSITION_FADE_INTO_COLOR, sDelayedWarpTimer, 0x00, 0x00, 0x00);
                break;

            case WARP_OP_STAR_EXIT:
                sDelayedWarpTimer = 32;
                sSourceWarpNodeId = WARP_NODE_DEFAULT;
                gSavedCourseNum = COURSE_NONE;
                play_transition(WARP_TRANSITION_FADE_INTO_MARIO, sDelayedWarpTimer, 0x00, 0x00, 0x00);
                break;

            case WARP_OP_DEATH:
                if (m->poisonMushroomDeathPending) {
                    sDelayedWarpOp = WARP_OP_GAME_OVER;
                    m->numLives = 0;
                }
                if (jrb_simpleflips_is_game_over()) {
                    sDelayedWarpOp = WARP_OP_GAME_OVER;
                    m->numLives = 0;
                }
                if (mario_character_is_unlock_death(m)) {
                    sDelayedWarpOp = WARP_OP_GAME_OVER;
                    m->numLives = 0;
                }
#ifdef ENABLE_LIVES
                if (m->numLives == 0) {
                    sDelayedWarpOp = WARP_OP_GAME_OVER;
                }
#endif
                player_stats_death(sDelayedWarpOp == WARP_OP_GAME_OVER, FALSE);
                game_timing_end_course();
                sDelayedWarpTimer = 48;
                sSourceWarpNodeId = WARP_NODE_DEATH;
                play_transition(WARP_TRANSITION_FADE_INTO_BOWSER, sDelayedWarpTimer, 0x00, 0x00, 0x00);
                play_sound(SOUND_MENU_BOWSER_LAUGH, gGlobalSoundSource);
#ifdef PREVENT_DEATH_LOOP
                m->isDead = TRUE;
#endif
                break;

            case WARP_OP_WARP_FLOOR:
                if ((m->floor) && (m->floor->force & 0xFF)) {
                    sSourceWarpNodeId = m->floor->force & 0xFF;
                } else {
                    sSourceWarpNodeId = WARP_NODE_WARP_FLOOR;
                    if (area_get_warp_node(sSourceWarpNodeId) == NULL) {
#ifdef ENABLE_LIVES
                        if (m->numLives == 0) {
                            sDelayedWarpOp = WARP_OP_GAME_OVER;
                        } else {
                            sSourceWarpNodeId = WARP_NODE_DEATH;
                        }
#else
                        sSourceWarpNodeId = WARP_NODE_DEATH;
#endif
                    }
                }

#ifdef PREVENT_DEATH_LOOP
                // Pit returns need the same refill even when their node stays in this area.
                if (sSourceWarpNodeId == WARP_NODE_DEATH
                    || (m->floor != NULL
                        && (m->floor->type == SURFACE_DEATH_PLANE
                            || m->floor->type == SURFACE_VERTICAL_WIND))) {
                    m->isDead = TRUE;
                }
#endif
                if (sSourceWarpNodeId == WARP_NODE_DEATH || sDelayedWarpOp == WARP_OP_GAME_OVER) {
                    player_stats_death(sDelayedWarpOp == WARP_OP_GAME_OVER, TRUE);
                    game_timing_end_course();
                }
                sDelayedWarpTimer = 20;
                play_transition(WARP_TRANSITION_FADE_INTO_CIRCLE, sDelayedWarpTimer, 0x00, 0x00, 0x00);
                break;

            case WARP_OP_LOOK_UP: // enter totwc
                sDelayedWarpTimer = 30;
                sSourceWarpNodeId = WARP_NODE_LOOK_UP;
                play_transition(WARP_TRANSITION_FADE_INTO_COLOR, sDelayedWarpTimer, 0xFF, 0xFF, 0xFF);
                play_sound(SOUND_MENU_STAR_SOUND, gGlobalSoundSource);
                break;

            case WARP_OP_SPIN_SHRINK: // bbh enter
                sDelayedWarpTimer = 30;
                sSourceWarpNodeId = GET_BPARAM2(m->usedObj->oBehParams);
                play_transition(WARP_TRANSITION_FADE_INTO_COLOR, sDelayedWarpTimer, 0xFF, 0xFF, 0xFF);
                break;

            case WARP_OP_TELEPORT:
                sDelayedWarpTimer = 20;
                sSourceWarpNodeId = GET_BPARAM2(m->usedObj->oBehParams);
                fadeMusic = !music_unchanged_through_warp(sSourceWarpNodeId);
                play_transition(WARP_TRANSITION_FADE_INTO_COLOR, sDelayedWarpTimer, 0xFF, 0xFF, 0xFF);
                break;

            case WARP_OP_WARP_DOOR:
                sDelayedWarpTimer = 20;
                sDelayedWarpArg = m->actionArg;
                sSourceWarpNodeId = GET_BPARAM2(m->usedObj->oBehParams);
                fadeMusic = !music_unchanged_through_warp(sSourceWarpNodeId);
                play_transition(WARP_TRANSITION_FADE_INTO_CIRCLE, sDelayedWarpTimer, 0x00, 0x00, 0x00);
                break;

            case WARP_OP_WARP_OBJECT:
                sDelayedWarpTimer = 20;
                sSourceWarpNodeId = GET_BPARAM2(m->usedObj->oBehParams);
                fadeMusic = !music_unchanged_through_warp(sSourceWarpNodeId);
                play_transition(WARP_TRANSITION_FADE_INTO_STAR, sDelayedWarpTimer, 0x00, 0x00, 0x00);
                break;

            case WARP_OP_CREDITS_START:
                sDelayedWarpTimer = 30;
                play_transition(WARP_TRANSITION_FADE_INTO_COLOR, sDelayedWarpTimer, 0x00, 0x00, 0x00);
                break;

            case WARP_OP_CREDITS_NEXT:
                if (gCurrCreditsEntry == &sCreditsSequence[0]) {
                    sDelayedWarpTimer = 60;
                    play_transition(WARP_TRANSITION_FADE_INTO_COLOR, sDelayedWarpTimer, 0x00, 0x00,
                                    0x00);
                } else {
                    sDelayedWarpTimer = 20;
                    play_transition(WARP_TRANSITION_FADE_INTO_COLOR, sDelayedWarpTimer, 0x00, 0x00,
                                    0x00);
                }
                fadeMusic = FALSE;
                break;
        }

        if (fadeMusic && gCurrDemoInput == NULL) {
            fadeout_music((3 * sDelayedWarpTimer / 2) * 8 - 2);
        }
    }

    return sDelayedWarpTimer;
}

/**
 * If a delayed warp is ready, initiate it.
 */
void initiate_delayed_warp(void) {
    struct ObjectWarpNode *warpNode;
    s32 destWarpNode;

    if (jrb_simpleflips_exit_locked()) {
#ifdef PUPPYPRINT_DEBUG
        gPuppyWarp = 0;
        gPuppyWarpArea = 0;
#endif
        if (!jrb_simpleflips_is_game_over()) {
            sDelayedWarpOp = WARP_OP_NONE;
            return;
        }
    }
#ifdef PUPPYPRINT_DEBUG
    if (gPuppyWarp) {
        initiate_warp(gPuppyWarp, gPuppyWarpArea, 0x0A, 0);
        sDelayedWarpOp = WARP_OP_NONE;
        reset_dialog_render_state();
        return;
    }
#endif

    if (sDelayedWarpOp != WARP_OP_NONE && --sDelayedWarpTimer == 0) {
        reset_dialog_render_state();

        if (gCurrDemoInput == NULL && !jrb_simpleflips_is_game_over()
            && gMarioState->yoshiCoinDeathPending && gMarioState->health == 0
            && (sDelayedWarpOp == WARP_OP_DEATH || sDelayedWarpOp == WARP_OP_GAME_OVER)) {
            gMarioState->yoshiCoinDeathPending = FALSE;
            gCurrCreditsEntry = NULL;
            initiate_warp(LEVEL_ENDING, 1, WARP_NODE_MAIN_ENTRY, WARP_FLAG_YOSHI_COIN_CAKE);
            sound_banks_enable(SEQ_PLAYER_SFX, SOUND_BANKS_ALL & ~SOUND_BANKS_DISABLED_AFTER_CREDITS);
        } else if (gDebugLevelSelect && (sDelayedWarpOp & WARP_OP_TRIGGERS_LEVEL_SELECT)
                   && sDelayedWarpOp != WARP_OP_CREDITS_START && sDelayedWarpOp != WARP_OP_CREDITS_NEXT
                   && sDelayedWarpOp != WARP_OP_CREDITS_END
                   && !mario_character_is_unlock_death(gMarioState)
                   && !gMarioState->poisonMushroomDeathPending && !jrb_simpleflips_is_game_over()) {
            warp_special(WARP_SPECIAL_LEVEL_SELECT);
        } else if (gCurrDemoInput != NULL) {
            if (sDelayedWarpOp == WARP_OP_DEMO_END) {
                warp_special(WARP_SPECIAL_INTRO_SPLASH_SCREEN);
            } else {
                warp_special(WARP_SPECIAL_MARIO_HEAD_REGULAR);
            }
        } else {
            switch (sDelayedWarpOp) {
                case WARP_OP_GAME_OVER:
                    save_file_reload();
                    if (mario_character_is_unlock_death(gMarioState)) {
                        save_file_arm_new_brother();
                        warp_special(WARP_SPECIAL_INTRO_SPLASH_SCREEN);
                    } else {
                        warp_special(WARP_SPECIAL_MARIO_HEAD_DIZZY);
                    }
                    break;

                case WARP_OP_CREDITS_END:
                    gCurrCreditsEntry = NULL;
                    initiate_warp(LEVEL_ENDING, 1, WARP_NODE_MAIN_ENTRY, WARP_FLAGS_NONE);
                    sound_banks_enable(SEQ_PLAYER_SFX,
                                       SOUND_BANKS_ALL & ~SOUND_BANKS_DISABLED_AFTER_CREDITS);
                    break;

                case WARP_OP_DEMO_NEXT:
                    warp_special(WARP_SPECIAL_MARIO_HEAD_REGULAR);
                    break;

                case WARP_OP_CREDITS_START:
                    gCurrCreditsEntry = &sCreditsSequence[0];
                    initiate_warp(gCurrCreditsEntry->levelNum, gCurrCreditsEntry->areaIndex,
                                  WARP_NODE_CREDITS_START, WARP_FLAGS_NONE);
                    break;

                case WARP_OP_CREDITS_NEXT:
                    sound_banks_disable(SEQ_PLAYER_SFX, SOUND_BANKS_ALL);

                    gCurrCreditsEntry++;
                    gCurrActNum = gCurrCreditsEntry->actNum & 0x07;
                    if ((gCurrCreditsEntry + 1)->levelNum == LEVEL_NONE) {
                        destWarpNode = WARP_NODE_CREDITS_END;
                    } else {
                        destWarpNode = WARP_NODE_CREDITS_NEXT;
                    }

                    initiate_warp(gCurrCreditsEntry->levelNum, gCurrCreditsEntry->areaIndex,
                                  destWarpNode, WARP_FLAGS_NONE);
                    break;

                default:
                    warpNode = area_get_warp_node(sSourceWarpNodeId);
                    assertf(warpNode, "No source warp node found for: 0x%02X", (u8) sSourceWarpNodeId);

                    initiate_warp(warpNode->node.destLevel & 0x7F, warpNode->node.destArea,
                                  warpNode->node.destNode, sDelayedWarpArg);

                    check_if_should_set_warp_checkpoint(&warpNode->node);
                    if (sWarpDest.type != WARP_TYPE_CHANGE_LEVEL) {
                        level_set_transition(2, NULL);
                    }
                    break;
            }
        }
    }
}

void update_hud_values(void) {
    if (gCurrCreditsEntry == NULL) {
        s16 numHealthWedges = gMarioState->health;

#ifdef BREATH_METER
        s16 numBreathWedges = gMarioState->breath > 0 ? gMarioState->breath >> 8 : 0;
#endif
        COND_BIT((gCurrCourseNum >= COURSE_MIN), gHudDisplay.flags, HUD_DISPLAY_FLAG_COIN_COUNT);

        if (gHudDisplay.coins < gMarioState->numCoins) {
            if (gGlobalTimer & 1) {
                u32 coinSound;
                if ((gMarioState->action & (ACT_FLAG_SWIMMING | ACT_FLAG_METAL_WATER))
                    || ((gMarioState->flags & MARIO_METAL_CAP)
                        && mario_is_head_underwater(gMarioState))) {
                    coinSound = SOUND_GENERAL_COIN_WATER;
                } else {
                    coinSound = SOUND_GENERAL_COIN;
                }

                gHudDisplay.coins++;
                play_sound(coinSound, gMarioState->marioObj->header.gfx.cameraToObject);
            }
        }

#ifdef ENABLE_LIVES
        if (gMarioState->numLives > MAX_NUM_LIVES) {
            gMarioState->numLives = MAX_NUM_LIVES;
        }
#endif

        if (gMarioState->numCoins > MAX_NUM_COINS) {
            gMarioState->numCoins = MAX_NUM_COINS;
        }

        if (gHudDisplay.coins > MAX_NUM_COINS) {
            gHudDisplay.coins = MAX_NUM_COINS;
        }

        gHudDisplay.stars = gMarioState->numStars;
        gHudDisplay.lives = gMarioState->numLives;
        gHudDisplay.keys = gMarioState->numKeys;

        if (numHealthWedges > gHudDisplay.wedges) {
            play_sound(SOUND_MENU_POWER_METER, gGlobalSoundSource);
        }
        gHudDisplay.wedges = numHealthWedges;

        COND_BIT((gMarioState->hurtCounter > 0), gHudDisplay.flags, HUD_DISPLAY_FLAG_EMPHASIZE_POWER);
#ifdef BREATH_METER
        gHudDisplay.breath = numBreathWedges;
        COND_BIT((gMarioState->breath > 0), gHudDisplay.flags, HUD_DISPLAY_FLAG_BREATH_METER);
#endif
    }
}

// Keep the scene moving during a warp without polling for another warp or pause.
void basic_update(void) {
    area_update_objects();
    update_hud_values();

    if (gCurrentArea != NULL) {
        update_camera(gCurrentArea->camera);
    }
}

// Both triangles span the same diagonal behind the trapdoor. Preserve camera collision.
static void castle_update_bowser_barrier(void) {
    if (gCurrLevelNum != LEVEL_CASTLE || gCurrAreaIndex != 1) {
        return;
    }
    s32 open = gMarioState->numStars == 89 && gCurrSaveFileNum >= 1
               && gCurrSaveFileNum <= NUM_SAVE_FILES && gCurrDemoInput == NULL
               && gCurrCreditsEntry == NULL && !game_options_secrets_blocked()
               && !save_file_has_discovered_bowser_void(gCurrSaveFileNum - 1);
    if (sCastleBarrierGeneration == gStaticSurfaceGeneration && open == sCastleBarrierOpen) {
        return;
    }
    sCastleBarrierGeneration = gStaticSurfaceGeneration;
    sCastleBarrierOpen = open;
    struct SurfaceQueryIterator walls = surface_query_cell(
        GET_CELL_COORD(-5730), GET_CELL_COORD(-4540), SPATIAL_PARTITION_WALLS, SURFACE_QUERY_STATIC);
    struct Surface *wall;
    while ((wall = surface_query_next(&walls)) != NULL) {
        if (wall->vertex1[0] + wall->vertex1[2] == -10270
            && wall->vertex2[0] + wall->vertex2[2] == -10270
            && wall->vertex3[0] + wall->vertex3[2] == -10270 && wall->vertex1[1] >= 717
            && wall->vertex2[1] >= 717 && wall->vertex3[1] >= 717) {
            wall->type = open ? SURFACE_CAMERA_BOUNDARY : SURFACE_DEFAULT;
        }
    }
}

static s32 castle_enter_bowser_void(void) {
    if (gCurrLevelNum != LEVEL_CASTLE || gCurrAreaIndex != 1 || !sCastleBarrierOpen
        || gMarioState->numStars != 89 || sDelayedWarpOp != WARP_OP_NONE || gWarpTransition.isActive
        || sWarpDest.type != WARP_TYPE_NOT_WARPING || sTransitionTimer != 0
        || (gMarioState->action & ACT_FLAG_INTANGIBLE)) {
        return FALSE;
    }
    // The painting spans X-Z = -1624..-755 on the diagonal wall at X+Z = -13166.
    const f32 *pos = gMarioState->pos;
    f32 across = pos[0] - pos[2];
    if (pos[0] + pos[2] > -13094.0f || pos[0] + pos[2] < -13168.0f || across < -1624.0f
        || across > -755.0f || pos[1] + 80 < 819 || pos[1] + 80 > 1434) {
        return FALSE;
    }
    if (!save_file_try_discover_bowser_void(gCurrSaveFileNum - 1)) {
        return FALSE;
    }
    castle_update_bowser_barrier();
    gCastleVoidFrame = 1;
    set_background_music(6, SEQ_LEVEL_SPOOKY, 0);
    return TRUE;
}

void level_exit_broken_clock(void) {
    struct ObjectWarpNode *exit = area_get_warp_node(WARP_NODE_DEFAULT);
    gSavedCourseNum = COURSE_NONE;
    initiate_warp(exit->node.destLevel & 0x7F, exit->node.destArea, exit->node.destNode,
                  WARP_FLAG_EXIT_COURSE);
}

void castle_mirror_room_load(void) {
    gCastleCarpetBroken = FALSE;
    sFakeLobbyDoorCaught = FALSE;
    gCastleMirrorVoidDoor = NULL;
    sMirrorPillars = 0;
    gCastleMirrorLost = FALSE;
    sMirrorSaveUnavailable = FALSE;
    sSecretLobbyReturnVisit = FALSE;
    if (gCurrLevelNum != LEVEL_CASTLE || (gCurrAreaIndex != 2 && !castle_secret_lobby_active())) {
        return;
    }

    // Resolve once before music, sign and finale initialization. If the retry
    // fails, keep the normal lobby route and disable the one-time mirror door.
    s32 bit = gCurrAreaIndex == 2 ? SAVE_EXTRA_MIRROR_LOST : SAVE_EXTRA_SECRET_LOBBY_CAKE;
    s32 status = save_file_extra_flag_status(gCurrSaveFileNum - 1, bit);
    if (status < 0) {
        status = save_file_extra_flag_status(gCurrSaveFileNum - 1, bit);
    }
    if (gCurrAreaIndex == 2) {
        gCastleMirrorLost = status > 0;
        sMirrorSaveUnavailable = status < 0;
    } else {
        sSecretLobbyReturnVisit = status > 0;
    }
}

s32 castle_carpet_pound(struct MarioState *m) {
    if (!CASTLE_FAKE_LOBBY_ENABLED || gCurrLevelNum != LEVEL_CASTLE || gCurrAreaIndex != 1
        || gCastleCarpetBroken || m->floor == NULL || m->floor->type != SURFACE_LOOK_UP_WARP
        || m->numStars != 33 || gHudDisplay.stars != 33 || !castle_lobby_light_active()
        || gCurrDemoInput != NULL || gCurrCreditsEntry != NULL || gCurrSaveFileNum < 1
        || gCurrSaveFileNum > NUM_SAVE_FILES || sDelayedWarpOp != WARP_OP_NONE
        || sWarpDest.type != WARP_TYPE_NOT_WARPING || gWarpTransition.isActive
        || game_options_secrets_blocked()
        || save_file_extra_flag(gCurrSaveFileNum - 1, SAVE_EXTRA_FAKE_LOBBY_ESCAPED)) {
        return FALSE;
    }

    castle_open_carpet_hole();
    m->floorHeight = find_floor(m->pos[0], m->pos[1], m->pos[2], &m->floor);
    mario_set_forward_vel(m, 0.0f);
    set_mario_action(m, ACT_FREEFALL, 0);
    m->vel[1] = -50.0f;
    m->particleFlags |= PARTICLE_MIST_CIRCLE | PARTICLE_HORIZONTAL_STAR;
    play_sound(SOUND_GENERAL_BREAK_BOX, m->marioObj->header.gfx.cameraToObject);
    return TRUE;
}

static void update_fake_lobby(struct MarioState *m) {
    if (gCurrLevelNum != LEVEL_CASTLE || sWarpDest.type != WARP_TYPE_NOT_WARPING
        || sDelayedWarpOp != WARP_OP_NONE) {
        return;
    }
    if (gCurrAreaIndex == 1 && gCastleCarpetBroken && m->pos[1] < -245.0f) {
        initiate_warp(LEVEL_CASTLE, CASTLE_FAKE_LOBBY_AREA, 0x0A, WARP_FLAGS_NONE);
    } else if (gCurrAreaIndex == CASTLE_FAKE_LOBBY_AREA) {
        f32 x = ABS(m->pos[0]);
        f32 z = m->pos[2];
        if (m->action == ACT_LEDGE_GRAB && m->floorHeight == 256.0f
            && ((x > 1680 && ABS(z) < 100) || (z > 1480 && x < 100))) {
            sFakeLobbyDoorCaught = TRUE;
        }

        // Jumping clear of the walls without catching a door returns Mario to the foyer.
        f32 distance = MAX(x, ABS(z));
        if (!sFakeLobbyDoorCaught && distance > 2100) {
            initiate_warp(LEVEL_CASTLE, CASTLE_FAKE_LOBBY_AREA, 0x0A, WARP_FLAGS_NONE);
        } else if (sFakeLobbyDoorCaught && distance > 3200) {
            if (save_file_set_extra_flag(gCurrSaveFileNum - 1, SAVE_EXTRA_FAKE_LOBBY_ESCAPED)) {
                initiate_warp(LEVEL_CASTLE_GROUNDS, 1, 0x04, WARP_FLAGS_NONE);
            } else {
                initiate_warp(LEVEL_CASTLE, CASTLE_FAKE_LOBBY_AREA, 0x0A, WARP_FLAGS_NONE);
            }
        }
    }
}

static s32 mirror_camera_faces_door(void) {
    // A nonnegative horizontal dot product includes both 90-degree boundaries.
    f32 dx = gLakituState.focus[0] - gLakituState.pos[0];
    f32 dz = gLakituState.focus[2] - gLakituState.pos[2];
    f32 x = 1670.0f - gLakituState.pos[0];
    f32 z = 1828.0f - gLakituState.pos[2];
    return (dx != 0 || dz != 0) && (x != 0 || z != 0) && dx * x + dz * z >= 0;
}

void castle_mirror_pound(const struct MarioState *m) {
    // Each cap is 102 or 103 units square. Use its exact lower corner.
    static const s16 corners[][2] = {
        { 3103, 3108 }, { 3718, 2698 }, { 3922, 650 }, { 3206, 240 }, { 3206, 1264 },
    };
    if (gCurrLevelNum != LEVEL_CASTLE || gCurrAreaIndex != 2 || gCastleMirrorLost
        || sMirrorSaveUnavailable || m->floorHeight != 1613.0f || gCurrDemoInput != NULL
        || gCurrCreditsEntry != NULL) {
        return;
    }
    if (game_options_secrets_blocked() || !mirror_camera_faces_door()) {
        return;
    }
    for (s32 i = 0; i < ARRAY_COUNT(corners); i++) {
        f32 u = m->pos[0] - corners[i][0];
        f32 v = m->pos[2] - corners[i][1];
        if (u >= 0 && u <= 103 && v >= 0 && v <= 103) {
            sMirrorPillars |= 1 << i;
            break;
        }
    }
}

static s32 mirror_room_exit(const struct MarioState *m) {
    return gCurrLevelNum == LEVEL_CASTLE && gCurrAreaIndex == 2
           && (m->actionArg & WARP_FLAG_DOOR_PULLED) && !(m->actionArg & WARP_FLAG_DOOR_IS_WARP)
           && m->usedObj->oPosX == 1670.0f && m->usedObj->oPosZ == 1828.0f;
}

// Sample the player's view before the automatic door camera takes over.
void castle_mirror_door_start(const struct MarioState *m) {
    gCastleMirrorVoidDoor = NULL;
    if (sMirrorPillars && mirror_room_exit(m)) {
        if (!mirror_camera_faces_door()) {
            sMirrorPillars = 0;
        } else if (sMirrorPillars == 0x1F && !gCastleMirrorLost && gCurrDemoInput == NULL
                   && gCurrCreditsEntry == NULL && !game_options_secrets_blocked()) {
            gCastleMirrorVoidDoor = m->usedObj;
        }
    }
}

void castle_mirror_door(const struct MarioState *m) {
    if (gCastleMirrorVoidDoor != NULL && gCastleMirrorVoidDoor == m->usedObj
        && !game_options_secrets_blocked()
        && save_file_set_extra_flag(gCurrSaveFileNum - 1, SAVE_EXTRA_MIRROR_LOST)) {
        initiate_warp(LEVEL_CASTLE, CASTLE_MIRROR_VOID_AREA, 0x0A, WARP_FLAGS_NONE);
    } else {
        gCastleMirrorVoidDoor = NULL;
    }
}

s32 play_mode_normal(void) {
    // Accept pause before objects sample this frame's action inputs or advance physics.
    // Pending transitions and demo-exit handling retain their existing priority.
    if (gCurrDemoInput == NULL && sCurrPlayMode == PLAY_MODE_NORMAL
        && !(gCurrLevelNum == LEVEL_CASTLE
             && (gCurrAreaIndex == CASTLE_MIRROR_VOID_AREA || gCurrAreaIndex == CASTLE_FAKE_LOBBY_AREA
                 || gCastleCarpetBroken
                 || (sWarpDest.type != WARP_TYPE_NOT_WARPING
                     && sWarpDest.areaIdx == CASTLE_MIRROR_VOID_AREA)))
        && sWarpDest.type != WARP_TYPE_CHANGE_LEVEL && sTransitionTimer == 0 && pressed_pause()) {
        lower_background_noise(1);
        cancel_rumble();
        gCameraMovementFlags |= CAM_MOVE_PAUSE_SCREEN;
        set_play_mode(PLAY_MODE_PAUSED);
        set_menu_mode(MENU_MODE_RENDER_PAUSE_SCREEN);
        return FALSE;
    }
#ifndef DISABLE_DEMO
    if (gCurrDemoInput != NULL) {
        print_intro_text();
        if (gPlayer1Controller->buttonPressed & END_DEMO) {
            level_trigger_warp(gMarioState,
                               gCurrLevelNum == LEVEL_PSS ? WARP_OP_DEMO_END : WARP_OP_DEMO_NEXT);
        } else if (!gWarpTransition.isActive && sDelayedWarpOp == WARP_OP_NONE
                   && (gPlayer1Controller->buttonPressed & START_BUTTON)) {
            level_trigger_warp(gMarioState, WARP_OP_DEMO_NEXT);
        }
    }
#endif

    player_stats_game_update();
    warp_area();
    if (gCastleMirrorVoidDoor != NULL && gMarioState->action != ACT_PULLING_DOOR) {
        gCastleMirrorVoidDoor = NULL;
    }
    castle_update_bowser_barrier();
    check_instant_warp();

    s32 updateGameplay = TRUE;
#ifdef PUPPYPRINT_DEBUG
    updateGameplay = !puppyprint_pauses_gameplay();
#endif
    if (updateGameplay) {
        if (sTimerRunning && gHudDisplay.timer < 17999) {
            gHudDisplay.timer++;
        }
        game_timing_runtime_update(sTransitionTimer == 0 && sWarpDest.type == WARP_TYPE_NOT_WARPING);
        area_update_objects();
    }
    update_hud_values();
    if (updateGameplay && gCurrentArea != NULL) {
        update_camera(gCurrentArea->camera);
    }

    hud_update_auto_visibility(gMarioState);

    if (castle_enter_bowser_void()) {
        return FALSE;
    }
    initiate_painting_warp();
    initiate_delayed_warp();
    update_fake_lobby(gMarioState);

    // If either initiate_painting_warp or initiate_delayed_warp initiated a
    // warp, change play mode accordingly.
    if (sCurrPlayMode == PLAY_MODE_NORMAL) {
        if (sWarpDest.type == WARP_TYPE_CHANGE_LEVEL) {
            set_play_mode(PLAY_MODE_CHANGE_LEVEL);
        } else if (sTransitionTimer != 0) {
            set_play_mode(PLAY_MODE_CHANGE_AREA);
        }
    }

    return FALSE;
}

static void secret_lobby_cake_fade_update(s16 *timer) {
    struct MarioBodyState *bodyState = gMarioState->marioBodyState;
    s32 alpha = MODEL_STATE_MASK * CLAMP(*timer, 0, 90) / 90;
    bodyState->modelState = (bodyState->modelState & ~MODEL_STATE_MASK) | MODEL_STATE_ALPHA | alpha;
    bodyState->capBlinkBlend = MARIO_CAP_BLINK_NONE;
}

static void secret_lobby_rejection_fade_update(s16 *timer) {
    struct MarioBodyState *body = gMarioState->marioBodyState;
    s32 alpha = MODEL_STATE_MASK * CLAMP(*timer, 0, 32) / 32;
    body->modelState = (body->modelState & ~MODEL_STATE_MASK) | MODEL_STATE_ALPHA | alpha;
    body->capBlinkBlend = MARIO_CAP_BLINK_NONE;
    if (*timer == 0) {
        player_stats_health(gMarioState->health, 0);
        gMarioState->health = 0;
        gMarioState->respawnHealCounter = 0;
        player_stats_death(TRUE, FALSE);
        game_timing_end_course();
        save_file_reload();
    }
}

void level_reject_secret_lobby(void) {
    sDelayedWarpOp = WARP_OP_NONE;
    reset_dialog_render_state();
    play_sound(SOUND_ACTION_TELEPORT, gGlobalSoundSource);
    // Bypass the debug level-select death route, and freeze movement through the fade.
    warp_special(WARP_SPECIAL_MARIO_HEAD_DIZZY);
    level_set_transition(32, secret_lobby_rejection_fade_update);
}

void level_warp_to_secret_lobby_cake(void) {
    if (!castle_lobby_finale_sun_ready()) {
        return;
    }
    gCurrCreditsEntry = NULL;
    sDispCreditsEntry = NULL;
    sDelayedWarpOp = WARP_OP_NONE;
    reset_dialog_render_state();
    initiate_warp(LEVEL_ENDING, 1, WARP_NODE_MAIN_ENTRY, WARP_FLAG_SECRET_LOBBY_CAKE);
    play_transition(WARP_TRANSITION_FADE_INTO_COLOR, 90, 255, 255, 255);
    // Freeze gameplay and C-Up aiming for the full fade.
    level_set_transition(90, secret_lobby_cake_fade_update);
}

void level_warp_to_castle_board_cake(void) {
    gCurrCreditsEntry = NULL;
    sDispCreditsEntry = NULL;
    sDelayedWarpOp = WARP_OP_NONE;
    reset_dialog_render_state();
    initiate_warp(LEVEL_ENDING, 1, WARP_NODE_MAIN_ENTRY, WARP_FLAG_CASTLE_BOARD_CAKE);
    play_transition(WARP_TRANSITION_FADE_INTO_COLOR, 30, 0, 0, 0);
    level_set_transition(30, update_warp_transition);
}

void level_warp_from_ending(void) {
    // Leave credits mode before the destination restores the saved character and gameplay state.
    gCurrCreditsEntry = NULL;
    sDispCreditsEntry = NULL;
    sDelayedWarpOp = WARP_OP_NONE;
    gSavedCourseNum = COURSE_NONE;
    gCurrActNum = 1;
    gSpecialTripleJump = FALSE;
    clear_cutscene_message();
    reset_dialog_render_state();
    sound_banks_enable(SEQ_PLAYER_SFX, SOUND_BANKS_ALL);
    if (game_options_secrets_blocked() || !physics_lab_is_available()) {
        initiate_warp(LEVEL_CASTLE_GROUNDS, 1, 0x32, WARP_FLAG_EXIT_COURSE);
    } else {
        initiate_warp(LEVEL_PHYSICS_LAB, 1, WARP_NODE_MAIN_ENTRY, WARP_FLAG_EXIT_COURSE);
    }
    fade_into_special_warp(WARP_SPECIAL_NONE, 0);
}

#ifdef REONUCAM
static void save_reonucam_speed_on_unpause(void) {
    gReonucamState.speed = game_options_get(GO_CAMERA_SPEED);
    if (gReonucamState.speed < REONUCAM_SPEED_COUNT
        && gReonucamState.speed != save_file_get_camera_speed()) {
        save_file_set_camera_speed(gReonucamState.speed);
    }
}
#endif

s32 play_mode_paused(void) {
    pause_easter_egg_update();
    update_paused_camera();
#ifdef REONUCAM
    if (gMenuOptSelectIndex != MENU_OPT_NONE) {
        save_reonucam_speed_on_unpause();
    }
#endif
    if (gMenuOptSelectIndex == MENU_OPT_NONE && gCurrDemoInput == NULL && gCurrCreditsEntry == NULL
        && !game_options_secrets_blocked()
        && mario_character_update_tas_code(&sPauseTasCodeProgress, gPlayer1Controller->buttonDown)) {
#ifdef REONUCAM
        // Commit the old file's preference before the shortcut reinitializes file state.
        save_reonucam_speed_on_unpause();
#endif
        game_options_save(game_options_active_file());
        lvl_prepare_tas_new_brother_start();
        lvl_restore_cap_on_file_start(0, LEVEL_CASTLE_GROUNDS);
        lvl_init_from_save_file(0, LEVEL_CASTLE_GROUNDS);
        reset_dialog_render_state();
        set_menu_mode(MENU_MODE_NONE);
        gMenuOptSelectIndex = MENU_OPT_NONE;
        raise_background_noise(1);
        gCameraMovementFlags &= ~CAM_MOVE_PAUSE_SCREEN;
        fade_into_special_warp(WARP_SPECIAL_NONE, 0);
        return FALSE;
    }
    if (gMenuOptSelectIndex == MENU_OPT_NONE) {
        set_menu_mode(MENU_MODE_RENDER_PAUSE_SCREEN);
    } else if (gMenuOptSelectIndex == MENU_OPT_DEFAULT) {
        raise_background_noise(1);
        gCameraMovementFlags &= ~CAM_MOVE_PAUSE_SCREEN;
        hud_reveal_after_pause();
        set_play_mode(PLAY_MODE_NORMAL);
#ifndef DISABLE_EXIT_COURSE
    } else { // MENU_OPT_EXIT_COURSE
        if (level_is_ending()) {
            level_warp_from_ending();
        } else if (gDebugLevelSelect && gCurrLevelNum != LEVEL_PHYSICS_LAB) {
            player_stats_warp(gCurrLevelNum, TRUE);
            game_timing_end_course();
            fade_into_special_warp(WARP_SPECIAL_LEVEL_SELECT, 1);
        } else {
            if (gCurrLevelNum == LEVEL_PHYSICS_LAB) {
                // Exit to the castle entrance even with death-on-exit enabled.
                initiate_warp(LEVEL_CASTLE_GROUNDS, 1, 0x32, WARP_FLAG_EXIT_COURSE);
                gSavedCourseNum = COURSE_NONE;
            } else {
#ifdef DEATH_ON_EXIT_COURSE
                struct ObjectWarpNode *warpNode = area_get_warp_node(WARP_NODE_DEATH);
                assertf(warpNode != NULL, "No death warp node could be found!");

                // Record the pause exit independently of the failure node's warp flags.
                player_stats_warp(gCurrLevelNum, TRUE);
                game_timing_end_course();
                initiate_warp(warpNode->node.destLevel & 0x7F, warpNode->node.destArea,
                              warpNode->node.destNode, WARP_FLAGS_NONE);
#else  // DEATH_ON_EXIT_COURSE
                initiate_warp(EXIT_COURSE_LEVEL, EXIT_COURSE_AREA, EXIT_COURSE_NODE,
                              WARP_FLAG_EXIT_COURSE);
                gSavedCourseNum = COURSE_NONE;
#endif // DEATH_ON_EXIT_COURSE
            }

            fade_into_special_warp(WARP_SPECIAL_NONE, 0);
            if (sWarpDest.type != WARP_TYPE_CHANGE_LEVEL) {
                set_play_mode(PLAY_MODE_CHANGE_AREA);
            }
        }

        gCameraMovementFlags &= ~CAM_MOVE_PAUSE_SCREEN;
#endif // DISABLE_EXIT_COURSE
    }

    return FALSE;
}

/**
 * Debug mode that lets you frame advance by pressing D-pad down. Unfortunately
 * it uses the pause camera, making it basically unusable in most levels.
 */
s32 play_mode_frame_advance(void) {
    if (gPlayer1Controller->buttonPressed & D_JPAD) {
        gCameraMovementFlags &= ~CAM_MOVE_PAUSE_SCREEN;
        play_mode_normal();
    } else if (gPlayer1Controller->buttonPressed & START_BUTTON) {
        gCameraMovementFlags &= ~CAM_MOVE_PAUSE_SCREEN;
        raise_background_noise(1);
        set_play_mode(PLAY_MODE_NORMAL);
    } else {
        gCameraMovementFlags |= CAM_MOVE_PAUSE_SCREEN;
    }

    return FALSE;
}

void level_set_transition(s16 length, void (*updateFunction)(s16 *)) {
    sTransitionTimer = length;
    sTransitionUpdate = updateFunction;
}

/**
 * Play the transition and then return to normal play mode.
 */
s32 play_mode_change_area(void) {
    // A dialogue owns its wait until dismissal. Counting down would wrap the timer.
    if (sTransitionTimer < 0) {
        if (get_dialog_id() != DIALOG_NONE) {
            player_stats_game_update();
        }
        return FALSE;
    }

    if (sTransitionUpdate != NULL) {
        sTransitionUpdate(&sTransitionTimer);
    }

    if (--sTransitionTimer == -1) {
        update_camera(gCurrentArea->camera);
        sTransitionTimer = 0;
        sTransitionUpdate = NULL;
        set_play_mode(PLAY_MODE_NORMAL);
    }

    return FALSE;
}

// Return the destination to the level script after the final callback at zero.
s32 play_mode_change_level(void) {
    if (sTransitionUpdate != NULL) {
        sTransitionUpdate(&sTransitionTimer);
    }

    if (--sTransitionTimer == -1) {
        gHudDisplay.flags = HUD_DISPLAY_NONE;
        sTransitionTimer = 0;
        sTransitionUpdate = NULL;

        if (sWarpDest.type != WARP_TYPE_NOT_WARPING) {
            return sWarpDest.levelNum;
        } else {
            return sSpecialWarpDest;
        }
    }

    return FALSE;
}

s32 update_level(void) {
    s32 changeLevel = FALSE;

    // Frame one is rendered on contact. Suspend gameplay and pause input until the cut back.
    if (gCastleVoidFrame != 0) {
        if (++gCastleVoidFrame == 301) {
            fadeout_background_music(SEQ_LEVEL_SPOOKY, 5 * 60 * gAudioUpdatesPerFrame);
        }
        if (gCastleVoidFrame < CASTLE_VOID_MESSAGE_FRAME + 60) {
            return FALSE;
        }
        gCastleVoidFrame = 0;
        initiate_warp(LEVEL_CASTLE, 1, 0x1F, WARP_FLAG_VOID_RETURN);
        warp_area();
    }

    switch (sCurrPlayMode) {
        case PLAY_MODE_NORMAL:
            changeLevel = play_mode_normal();
            break;
        case PLAY_MODE_PAUSED:
            gMarioState->forcedPauseButtons = 0;
            changeLevel = play_mode_paused();
            break;
        case PLAY_MODE_CHANGE_AREA:
            if (sWarpDest.type != WARP_TYPE_NOT_WARPING) {
                gMarioState->forcedPauseButtons = 0;
            } else if (sTransitionUpdate == NULL) {
                mario_buffer_forced_pause_input();
            }
            changeLevel = play_mode_change_area();
            break;
        case PLAY_MODE_CHANGE_LEVEL:
            gMarioState->forcedPauseButtons = 0;
            changeLevel = play_mode_change_level();
            break;
        case PLAY_MODE_FRAME_ADVANCE:
            gMarioState->forcedPauseButtons = 0;
            changeLevel = play_mode_frame_advance();
            break;
    }

    if (changeLevel) {
        reset_volume();
        enable_background_sound();
    }

    return changeLevel;
}

#ifdef PUPPYPRINT_DEBUG
extern u32 gInitLevelTime;

static s32 debug_warp_entry_node(s32 areaIndex) {
    if (gCurrLevelNum == LEVEL_CASTLE
        && (areaIndex == CASTLE_MIRROR_VOID_AREA || areaIndex == CASTLE_FAKE_LOBBY_AREA)) {
        return -1;
    }
    if (areaIndex <= 0 || areaIndex >= AREA_COUNT || gAreas[areaIndex].graphNode == NULL
        || gAreas[areaIndex].camera == NULL) {
        return -1;
    }

    s32 fallbackNode = -1;
    for (struct SpawnInfo *spawn = gAreas[areaIndex].objectSpawnInfos; spawn != NULL;
         spawn = spawn->next) {
        u32 type = get_mario_spawn_type_from_behavior(spawn->behaviorScript);
        if (type == MARIO_SPAWN_NONE || type == MARIO_SPAWN_DEATH || type == MARIO_SPAWN_PAINTING_DEATH
            || type == MARIO_SPAWN_AIRBORNE_DEATH || type == MARIO_SPAWN_LAUNCH_DEATH
            || type == MARIO_SPAWN_HARD_AIR_KNOCKBACK) {
            continue;
        }
        s32 id = (spawn->behaviorArg >> 16) & 0xFF;
        for (struct ObjectWarpNode *node = gAreas[areaIndex].warpNodes; node != NULL;
             node = node->next) {
            if (node->node.id == id) {
                if (id == WARP_NODE_MAIN_ENTRY) {
                    return id;
                }
                if (fallbackNode < 0) {
                    fallbackNode = id;
                }
                break;
            }
        }
    }
    return fallbackNode;
}

// Resolve against the destination script's active objects, after act filtering and before loading.
static void resolve_debug_warp_destination(void) {
    s32 area = sWarpDest.areaIdx;
    s32 node = debug_warp_entry_node(area);
    if (node < 0) {
        area = gPlayerSpawnInfos[0].areaIndex;
        node = debug_warp_entry_node(area);
    }
    if (node < 0) {
        for (area = 1; area < AREA_COUNT; area++) {
            node = debug_warp_entry_node(area);
            if (node >= 0) {
                break;
            }
        }
    }
    if (node >= 0) {
        sWarpDest.areaIdx = area;
        sWarpDest.nodeId = node;
    } else {
        // A playable script without warp objects can still use its authored MARIO_POS.
        sWarpDest.type = WARP_TYPE_NOT_WARPING;
        sHealOnCourseEntry = FALSE;
        gPuppyWarp = 0;
        gPuppyWarpArea = 0;
    }
}
#endif

s32 init_level(void) {
    s32 fadeFromColor = FALSE;

    // Apply pending rules before loading Mario and initializing arena objects.
    game_options_runtime_restart();
    // Publish the new visit's permission before the audio thread starts its music.
    gCastleClock.blocked = game_options_secrets_blocked();
    game_timing_end_course();

    jrb_simpleflips_reset();

    set_play_mode(PLAY_MODE_NORMAL);

    sDelayedWarpOp = WARP_OP_NONE;
    level_set_transition(0, NULL);
    sSpecialWarpDest = WARP_SPECIAL_NONE;

    g100CoinStarSpawned = FALSE;

    // Keep exit rewards from the global bank. Level-local model IDs can now refer to other actors.
    if (gStarModelLastCollected != MODEL_BOWSER_KEY
#ifdef STAR_DANCE_USES_STARS_MODEL
        && gStarModelLastCollected != MODEL_TRANSPARENT_STAR
#endif
    ) {
        gStarModelLastCollected = MODEL_STAR;
    }

    gHudDisplay.flags = gCurrCreditsEntry == NULL ? HUD_DISPLAY_DEFAULT : HUD_DISPLAY_NONE;
    hud_reset_auto_visibility();

    sTimerRunning = FALSE;

#ifdef PUPPYPRINT_DEBUG
    if (gPuppyWarp != 0 && sWarpDest.type != WARP_TYPE_NOT_WARPING) {
        resolve_debug_warp_destination();
    }
#endif

    if (sWarpDest.type != WARP_TYPE_NOT_WARPING) {
        if (sWarpDest.nodeId >= WARP_NODE_CREDITS_MIN) {
            warp_credits();
        } else {
            warp_level();
        }
    } else {
        if (gPlayerSpawnInfos[0].areaIndex >= 0) {
            load_mario_area();
            init_mario();
            protect_mario_from_entry_fall();
        }

        if (gCurrentArea != NULL) {
            reset_camera(gCurrentArea->camera);

            if (gCurrDemoInput != NULL) {
                set_mario_action(gMarioState, ACT_IDLE, 0);
            } else if (gMarioState->action != ACT_UNINITIALIZED) {
                if (gCurrLevelNum == LEVEL_CASTLE_GROUNDS
                    && save_file_new_brother_intro_pending(gCurrSaveFileNum - 1)) {
                    set_mario_action(gMarioState, ACT_INTRO_CUTSCENE, 0);
                    fadeFromColor = TRUE;
                } else if (!gDebugLevelSelect) {
#ifndef PEACH_SKIP
                    if (!save_file_exists(gCurrSaveFileNum - 1)) {
                        set_mario_action(gMarioState, ACT_INTRO_CUTSCENE, 0);
                        fadeFromColor = TRUE;
                    } else
#endif
                    {
                        set_mario_action(gMarioState, ACT_IDLE, 0);
                    }
                }
            }
        }
        if (fadeFromColor) {
            play_transition(WARP_TRANSITION_FADE_FROM_COLOR, 0x5A, 0xFF, 0xFF, 0xFF);
        } else {
            play_transition(WARP_TRANSITION_FADE_FROM_STAR, 0x10, 0xFF, 0xFF, 0xFF);
        }

        if (gCurrDemoInput == NULL) {
#ifdef BETTER_REVERB
            gBetterReverbPresetValue = gCurrentArea->betterReverbPreset;
#endif
            if (secret_lobby_music_muted()) {
                init_area_without_music(gCurrentArea->musicParam);
            } else {
                set_background_music(gCurrentArea->musicParam, gCurrentArea->musicParam2, 0);
            }
        }
    }
    if (gCurrDemoInput == NULL) {
        cancel_rumble();
    }

    if (gMarioState->action == ACT_INTRO_CUTSCENE) {
        sound_banks_disable(SEQ_PLAYER_SFX, SOUND_BANKS_DISABLED_DURING_INTRO_CUTSCENE);
    }

#ifdef PUPPYPRINT_DEBUG
    if (gInitLevelTime) {
        u32 totalTime = osGetCount() - gInitLevelTime;
        append_puppyprint_log("Level loaded in %2.3fs.",
                              (f64) OS_CYCLES_TO_USEC(totalTime) / 1000000.0f);
        gInitLevelTime = 0;
    }
#endif

    return TRUE;
}

/**
 * Initialize the current level if initOrUpdate is 0, or update the level if it is 1.
 */
s32 lvl_init_or_update(s16 initOrUpdate, UNUSED s32 unused) {
    return (initOrUpdate ? update_level() : init_level());
}

void lvl_prepare_tas_new_brother_start(void) {
    if (game_options_secrets_blocked()) {
        return;
    }
    // Finish records and the old visit while their file, level and area still own them.
    player_stats_warp(LEVEL_CASTLE_GROUNDS, TRUE);
    game_timing_end_course();
    save_file_unlock_tas_new_brother();
    gCurrSaveFileNum = SAVE_FILE_C + 1;
    sTasNewBrotherStartPending = TRUE;
}

s32 lvl_init_from_save_file(UNUSED s16 initOrUpdate, s32 levelNum) {
    gCastleVoidFrame = 0;
    sWarpDest.type = WARP_TYPE_NOT_WARPING;
    sHealOnCourseEntry = FALSE;
    sDelayedWarpOp = WARP_OP_NONE;
    if (levelNum == LEVEL_PHYSICS_LAB && !physics_lab_is_available()) {
        levelNum = LEVEL_CASTLE_GROUNDS;
    }
    if (gCurrDemoInput == NULL) {
        game_start_rng_session();
    }
    // Demos have no active options or timing slot. Save indices are zero-based.
    game_options_select_file(gCurrDemoInput == NULL ? gCurrSaveFileNum - 1 : -1);
    game_timing_select_file(gCurrDemoInput == NULL ? gCurrSaveFileNum - 1 : -1);
    game_options_runtime_update();
    if (gCurrDemoInput == NULL) {
#ifdef REONUCAM
        if (!game_options_has_record(gCurrSaveFileNum - 1)) {
            game_options_set(GO_CAMERA_SPEED, save_file_get_camera_speed());
        }
        if (!save_file_exists(gCurrSaveFileNum - 1) && game_options_input_has_gamecube()
            && game_options_camera_stick_unselected(gCurrSaveFileNum - 1)) {
            game_options_set(GO_CAMERA_STICK, GAME_OPTIONS_CAMERA_STICK_GAMECUBE);
        }
        gReonucamState.speed = game_options_get(GO_CAMERA_SPEED);
#endif
        simpleflips_scream_load_file(gCurrSaveFileNum);
        save_file_start_new_brother(gCurrSaveFileNum - 1);
        mario_character_load_file(gCurrSaveFileNum - 1);
        if (save_file_new_brother_intro_pending(gCurrSaveFileNum - 1)) {
            levelNum = LEVEL_CASTLE_GROUNDS;
            gDebugLevelSelect = FALSE;
        } else if (!gDebugLevelSelect && !game_options_secrets_blocked() && physics_lab_is_available()
                   && save_file_has_completed_game(gCurrSaveFileNum - 1)) {
            levelNum = LEVEL_PHYSICS_LAB;
            gCurrActNum = 1;
        }
    }
#if defined(ENABLE_VANILLA_LEVEL_SPECIFIC_CHECKS) && !defined(DEBUG) && !defined(DEBUG_ALL)
    gNeverEnteredCastle = !save_file_exists(gCurrSaveFileNum - 1)
                          || save_file_new_brother_intro_pending(gCurrSaveFileNum - 1);
#else
    gNeverEnteredCastle = 0;
#endif
    gCurrLevelNum = levelNum;
    gCurrCourseNum = COURSE_NONE;
    gSavedCourseNum = COURSE_NONE;
    gCurrCreditsEntry = NULL;
    gSpecialTripleJump = FALSE;

    init_mario_from_save_file();
    disable_warp_checkpoint();
    select_mario_cam_mode();
    set_yoshi_as_not_dead();

    if (sTasNewBrotherStartPending) {
        sTasNewBrotherStartPending = FALSE;
        gCurrLevelNum = LEVEL_CASTLE_GROUNDS;
        levelNum = gCurrLevelNum;
        gDebugLevelSelect = FALSE;
        // File initialization cleared the action. The warp needs an active one to spawn Mario.
        gMarioState->action = ACT_IDLE;
        // Force a fresh load even when the code was entered in the grounds pause menu.
        initiate_warp(LEVEL_CASTLE_GROUNDS, 1, 0x32, WARP_FLAG_EXIT_COURSE);
    }

    return levelNum;
}

// Debug shortcuts must not hide an earned or already active File C.
s32 lvl_should_skip_file_select(UNUSED s16 arg, UNUSED s32 unused) {
    return !save_file_new_brother_pending() && !save_file_is_new_brother(SAVE_FILE_C);
}

s32 lvl_can_boot_test_level(s16 level, UNUSED s32 unused) {
    return level != LEVEL_PHYSICS_LAB || physics_lab_is_available();
}

s32 lvl_restore_cap_on_file_start(UNUSED s16 arg, s32 levelNum) {
    u32 lostCapFlags = SAVE_FLAG_CAP_ON_GROUND | SAVE_FLAG_CAP_ON_KLEPTO | SAVE_FLAG_CAP_ON_UKIKI
                       | SAVE_FLAG_CAP_ON_MR_BLIZZARD;

    if (save_file_get_flags() & lostCapFlags) {
        save_file_clear_flags(lostCapFlags);
    }
    return levelNum;
}

s32 lvl_set_current_level(UNUSED s16 initOrUpdate, s32 levelNum) {
    s32 warpCheckpointActive = sWarpCheckpointActive;

    // Catch direct level requests before the level-script table loads any Lab assets.
    if (levelNum == LEVEL_PHYSICS_LAB && !physics_lab_is_available()) {
        if (sWarpDest.type != WARP_TYPE_NOT_WARPING) {
            sWarpDest = (struct WarpDest){
                .type = WARP_TYPE_CHANGE_LEVEL,
                .levelNum = LEVEL_CASTLE_GROUNDS,
                .areaIdx = 1,
                .nodeId = 0x32,
                .arg = WARP_FLAG_EXIT_COURSE,
            };
        }
        levelNum = LEVEL_CASTLE_GROUNDS;
    }
    sWarpCheckpointActive = FALSE;
    gCurrLevelNum = levelNum;
    gCurrCourseNum = gLevelToCourseNumTable[levelNum - 1];

    if (gCurrDemoInput != NULL || gCurrCreditsEntry != NULL || gCurrCourseNum == COURSE_NONE) {
        return FALSE;
    }

    if (gCurrLevelNum != LEVEL_BOWSER_1 && gCurrLevelNum != LEVEL_BOWSER_2
        && gCurrLevelNum != LEVEL_BOWSER_3) {
        gMarioState->numCoins = 0;
        gHudDisplay.coins = 0;
        gCurrCourseStarFlags =
            save_file_get_star_flags(gCurrSaveFileNum - 1, COURSE_NUM_TO_INDEX(gCurrCourseNum));
    }

    if (gSavedCourseNum != gCurrCourseNum) {
        gSavedCourseNum = gCurrCourseNum;
        disable_warp_checkpoint();
    }

    if (gCurrCourseNum > COURSE_STAGES_MAX || warpCheckpointActive) {
        return FALSE;
    }

#if defined(TEST_LEVEL) && defined(TEST_ACT)
    if (levelNum == TEST_LEVEL && !gDebugLevelSelect) {
        gCurrActNum = TEST_ACT;
        return FALSE;
    }
#endif

    return !gDebugLevelSelect;
}

/**
 * Play the "thank you so much for to playing my game" sound.
 */
static s32 sYoshiCoinCakeActive;
static s32 sCastleBoardCakeActive;
static s32 sSecretLobbyCakeActive;

// Select by the current warp, never by the persistent return-visit flag.
s32 lvl_load_ending_art(UNUSED s16 arg, UNUSED s32 levelNum) {
    if (sSecretLobbyCakeActive) {
        load_segment_decompress(SEGMENT_LEVEL_DATA, _bunny_segment_7SegmentRomStart,
                                _bunny_segment_7SegmentRomEnd);
    } else {
        load_segment_decompress(SEGMENT_LEVEL_DATA, _ending_segment_7SegmentRomStart,
                                _ending_segment_7SegmentRomEnd);
    }
    return TRUE;
}

s32 lvl_play_the_end_screen_sound(UNUSED s16 initOrUpdate, UNUSED s32 levelNum) {
    if (sYoshiCoinCakeActive) {
        yoshi_cake_pcm_start();
    } else {
        play_sound(SOUND_MENU_THANK_YOU_PLAYING_MY_GAME, gGlobalSoundSource);
    }
    return TRUE;
}

#define END_SCREEN_IDLE_FRAMES (10 * 30)
#define SECRET_LOBBY_SAVE_RETRY_UPDATES 150

// The cake has no Mario or camera: service menus and transitions without gameplay updates.
s32 lvl_end_screen(s16 initOrUpdate, UNUSED s32 levelNum) {
    static s32 sEndScreenTimer;
    static s32 sSecretSaveRetry;
    s32 changeLevel;
    if (!initOrUpdate) {
        sYoshiCoinCakeActive = (sWarpDest.arg & WARP_FLAG_YOSHI_COIN_CAKE) != 0;
        sCastleBoardCakeActive = (sWarpDest.arg & WARP_FLAG_CASTLE_BOARD_CAKE) != 0;
        sSecretLobbyCakeActive = (sWarpDest.arg & WARP_FLAG_SECRET_LOBBY_CAKE) != 0;
        sSecretSaveRetry = 0;
        if (sSecretLobbyCakeActive
            && !save_file_set_extra_flag(gCurrSaveFileNum - 1, SAVE_EXTRA_SECRET_LOBBY_CAKE)) {
            sSecretSaveRetry = 1; // First update after the ending fades in.
        }
        sWarpDest.arg = WARP_FLAGS_NONE;
        if (sYoshiCoinCakeActive || sCastleBoardCakeActive) {
            fadeout_music(1);
        }
        sEndScreenTimer = 0;
        sWarpDest.type = WARP_TYPE_NOT_WARPING;
        sHealOnCourseEntry = FALSE;
        sDelayedWarpOp = WARP_OP_NONE;
        gCurrCreditsEntry = NULL;
        sDispCreditsEntry = NULL;
        gHudDisplay.flags = HUD_DISPLAY_NONE;
        clear_cutscene_message();
        set_play_mode(PLAY_MODE_NORMAL);
        reset_dialog_render_state();
        set_menu_mode(MENU_MODE_NONE);
        gMenuOptSelectIndex = MENU_OPT_NONE;
        // A direct boot into cake has no Mario; permit normal Mario initialization on departure.
        gMarioState->action = ACT_IDLE;
        gMarioState->yoshiCoinDeathPending = FALSE;
#ifdef PUPPYPRINT_DEBUG
        // Consume the request that brought us here before accepting the next selection.
        gPuppyWarp = 0;
        gPuppyWarpArea = 0;
#endif
    }
#ifdef PUPPYPRINT_DEBUG
    else if (gPuppyWarp) {
        sCastleBoardCakeActive = FALSE;
        if (sYoshiCoinCakeActive) {
            pause_pcm_stop();
            sYoshiCoinCakeActive = FALSE;
        }
        if (sSecretLobbyCakeActive) {
            initiate_warp(LEVEL_CASTLE_GROUNDS, 1, 0x0A, WARP_FLAGS_NONE);
            sSecretLobbyCakeActive = FALSE;
        } else {
            initiate_warp(gPuppyWarp, gPuppyWarpArea, 0x0A, WARP_FLAGS_NONE);
        }
        // Selecting cake again also reloads its script; it has no in-area Mario warp.
        sWarpDest.type = WARP_TYPE_CHANGE_LEVEL;
        reset_volume();
        enable_background_sound();
        return sWarpDest.levelNum;
    }
#endif
    if (initOrUpdate) {
        switch (sCurrPlayMode) {
            case PLAY_MODE_NORMAL:
                if (sSecretLobbyCakeActive) {
                    if (sSecretSaveRetry > 0 && --sSecretSaveRetry == 0
                        && !save_file_set_extra_flag(gCurrSaveFileNum - 1,
                                                     SAVE_EXTRA_SECRET_LOBBY_CAKE)) {
                        sSecretSaveRetry = SECRET_LOBBY_SAVE_RETRY_UPDATES;
                    }
                    return FALSE; // Indefinite finale: no pause and no idle timer overflow.
                }
                if (!sYoshiCoinCakeActive && !sCastleBoardCakeActive && pressed_pause()) {
                    lower_background_noise(1);
                    cancel_rumble();
                    gCameraMovementFlags |= CAM_MOVE_PAUSE_SCREEN;
                    set_play_mode(PLAY_MODE_PAUSED);
                    set_menu_mode(MENU_MODE_RENDER_PAUSE_SCREEN);
                } else if (++sEndScreenTimer >= END_SCREEN_IDLE_FRAMES
                           && (!sYoshiCoinCakeActive || !yoshi_cake_pcm_is_playing())) {
                    if (sYoshiCoinCakeActive || sCastleBoardCakeActive) {
                        sYoshiCoinCakeActive = FALSE;
                        sCastleBoardCakeActive = FALSE;
                        save_file_reload();
                        fade_into_special_warp(WARP_SPECIAL_MARIO_HEAD_DIZZY, 0);
                    } else {
                        level_warp_from_ending();
                    }
                }
                break;
            case PLAY_MODE_PAUSED:
                if (sSecretLobbyCakeActive) {
                    set_menu_mode(MENU_MODE_NONE);
                    set_play_mode(PLAY_MODE_NORMAL);
                    return FALSE;
                }
                play_mode_paused();
                break;
            case PLAY_MODE_CHANGE_LEVEL:
                changeLevel = play_mode_change_level();
                if (changeLevel) {
                    if (sSecretLobbyCakeActive) {
                        initiate_warp(LEVEL_CASTLE_GROUNDS, 1, 0x0A, WARP_FLAGS_NONE);
                        sWarpDest.type = WARP_TYPE_CHANGE_LEVEL;
                        sSecretLobbyCakeActive = FALSE;
                        changeLevel = LEVEL_CASTLE_GROUNDS;
                    }
                    reset_volume();
                    enable_background_sound();
                }
                return changeLevel;
        }
    }
    return FALSE;
}
