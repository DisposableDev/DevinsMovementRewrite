#include "game_timing_runtime.h"

#include <string.h>
#include "sm64.h"
#include "area.h"
#include "dialog_ids.h"
#include "game_init.h"
#include "game_options.h"
#include "game_options_menu.h"
#include "game_options_runtime.h"
#include "game_timing.h"
#include "gfx_dimensions.h"
#include "hud.h"
#include "ingame_menu.h"
#include "interaction.h"
#include "level_update.h"
#include "main.h"
#include "mario.h"
#include "mario_actions_automatic.h"
#include "mario_actions_cutscene.h"
#include "mario_character.h"
#include "object_helpers.h"
#include "object_list_processor.h"
#include "player_stats_menu.h"
#include "save_file.h"
#include "segment2.h"

#ifdef VERSION_US
#include "textures/segment2/hud_timer_atlas.inc.h"
#endif

static s32 sPenguinRaceAccepted;
static u32 sWorldClockFrame;
static s32 sWorldClockRunning;

// Observe shared cheat state before deciding this attempt's eligibility.
static s32 timing_tainted(void) {
    return game_options_secrets_blocked();
}

void game_timing_runtime_entered(void) {
    sPenguinRaceAccepted = FALSE;
    if (game_options_runtime_allowed() && game_timing_state()->file == game_options_active_file()) {
        game_timing_level_entered(gCurrCourseNum, gCurrLevelNum, timing_tainted());
    }
}

void game_timing_runtime_penguin_race(s32 accepted) {
    sPenguinRaceAccepted = accepted;
}

void game_timing_runtime_update(s32 running) {
    sWorldClockRunning = FALSE;
    if (!game_options_runtime_allowed()) {
        return;
    }
    s32 marioFrozen = (gTimeStopState & TIME_STOP_ACTIVE)
                      && (gTimeStopState & (TIME_STOP_MARIO_AND_DOORS | TIME_STOP_ALL_OBJECTS));
    running = running && gCurrentArea && gMarioState && gMarioState->action != ACT_UNINITIALIZED
              && !marioFrozen
              && (!(gMarioState->action & ACT_FLAG_INTANGIBLE)
                  || (gMarioState->action == ACT_IN_CANNON
                      && gMarioState->actionState == ACT_STATE_IN_CANNON_READY))
              && gMarioState->health > 0 && !gWarpTransition.isActive && get_dialog_id() == DIALOG_NONE;
    sWorldClockFrame = gGlobalTimer;
    sWorldClockRunning = running;
    u32 ticksPerUpdate = gPal50 ? GAME_TIMING_PAL50_TICKS_PER_UPDATE : GAME_TIMING_TICKS_PER_UPDATE;
    game_timing_update(gGlobalTimer, game_options_active_file(), running ? ticksPerUpdate : 0,
                       timing_tainted());
}

s32 game_timing_runtime_cap_clock_running(void) {
    return sWorldClockRunning && sWorldClockFrame == gGlobalTimer;
}

void game_timing_runtime_coin(struct Object *obj) {
    s32 red = obj_has_model(obj, MODEL_RED_COIN) || obj_has_model(obj, MODEL_RED_COIN_NO_SHADOW);
    game_timing_collect_coin(game_options_active_file(), obj->oDamageOrCoinValue, red);
}

void game_timing_runtime_power_cap(u32 capFlag) {
    if (capFlag & MARIO_SPECIAL_CAPS) {
        enum GameTimingCap cap = GAME_TIMING_CAP_OTHER;
        if (capFlag == MARIO_WING_CAP) {
            cap = GAME_TIMING_CAP_WING;
        } else if (capFlag == MARIO_VANISH_CAP) {
            cap = GAME_TIMING_CAP_VANISH;
        }
        game_timing_collect_power_cap(game_options_active_file(), cap);
    }
}

void game_timing_runtime_star(struct Object *obj, u32 star) {
    if (!game_options_runtime_allowed()) {
        return;
    }
    // Arena rewards follow the time recorded on the final bomb hit.
    if (obj_has_model(obj, MODEL_BOWSER_KEY) || (obj->oInteractionSubtype & INT_SUBTYPE_GRAND_STAR)
        || game_timing_state()->bowserFight) {
        return;
    }
    s32 course = gCurrCourseNum;
#ifdef GLOBAL_STAR_IDS
    course = star / GAME_TIMING_STARS;
    star %= GAME_TIMING_STARS;
#endif
    s32 file = game_options_active_file();
    if (game_timing_state()->collectingStar) {
        return;
    }
    if (game_timing_collect_star(file, course, star, 0, timing_tainted())) {
        game_timing_checkpoint(file);
    }
    game_timing_pause_for_star(file);
}

void game_timing_runtime_bowser_defeated(void) {
    if (!game_options_runtime_allowed()) {
        return;
    }
    s32 file = game_options_active_file();
    s32 pendingDamage = gMarioState != NULL && gMarioState->hurtCounter > 0;
    if (game_timing_finish_bowser(file, pendingDamage, timing_tainted())) {
        game_timing_checkpoint(file);
    }
}

u8 game_timing_runtime_completed_badges(void) {
    if (!game_options_runtime_allowed() || !game_options_get(GO_BADGE_ELIGIBILITY)
        || gLastCompletedStarNum == 0) {
        return 0;
    }

    s32 course = gLastCompletedCourseNum;
    s32 key = gStarModelLastCollected == MODEL_BOWSER_KEY && game_timing_is_bowser_course(course);
    s32 star = key ? GAME_TIMING_BOWSER_FIGHT_SLOT : gLastCompletedStarNum - 1;
#ifdef GLOBAL_STAR_IDS
    if (!key) {
        course = star / GAME_TIMING_STARS;
        star %= GAME_TIMING_STARS;
    }
#endif
    u8 earned = game_timing_earned_badges(game_options_active_file(), course, star);
    return earned == GAME_TIMING_BADGES_ALL ? GAME_TIMING_BADGE_CROWN : earned;
}

u8 game_timing_runtime_no_exit_badges(void) {
    u32 action = gMarioState->action;
    if ((gMarioState->actionArg & 1)
        && (action == ACT_STAR_DANCE_NO_EXIT || action == ACT_STAR_DANCE_WATER
            || action == ACT_FALL_AFTER_STAR_GRAB)) {
        return game_timing_runtime_completed_badges();
    }
    return 0;
}

u8 game_timing_uses_badge_row(void) {
    const struct GameTimingState *state = game_timing_state();
    return state->activeCourse && !state->bowserFinished && state->course == gCurrCourseNum
           && game_options_get(GO_BADGE_ELIGIBILITY) && game_options_runtime_allowed()
           && state->file == game_options_active_file();
}

u8 game_timing_visible_badges(void) {
    const struct GameTimingState *state = game_timing_state();
    if (!game_timing_uses_badge_row() || pause_statistics_is_open() || state->collectingStar) {
        return 0;
    }

    s32 first = state->course <= COURSE_STAGES_MAX ? gCurrActNum - 1 : 0;
    if (sPenguinRaceAccepted && state->course == COURSE_CCM && gCurrAreaIndex == 2) {
        first = STAR_BP_ACT_3;
    }
    s32 end = game_timing_record_count(state->course);
    if (first < 0 || first >= end) {
        return 0;
    }
    if (game_timing_is_bowser_course(state->course)) {
        first = state->bowserFight ? GAME_TIMING_BOWSER_FIGHT_SLOT : 0;
        end = first + 1;
    } else if (state->course <= COURSE_STAGES_MAX) {
        end = first + 1;
    }
    s32 tainted = timing_tainted();
    u8 badges = 0;
    u8 available = 0;
    for (s32 star = first; star < end; star++) {
        if (!(state->submittedStarMask & (1 << star))) {
            available = GAME_TIMING_BADGES_ALL;
            badges |= game_timing_badge_eligibility(state->file, state->course, star, tainted);
        }
    }
    if (game_options_get(GO_INVERT_BADGE_VISIBILITY)) {
        badges ^= available;
    }
    return badges;
}

static void render_badge_eligibility(u8 badges, u8 alpha) {
    if (!badges) {
        return;
    }
    s16 x = GFX_DIMENSIONS_RECT_FROM_LEFT_EDGE(HUD_ELIGIBILITY_BADGES_X) + hud_counter_offset_x();
    s16 top = HUD_ELIGIBILITY_BADGES_TOP;
    if (gHudDisplay.flags & HUD_DISPLAY_FLAG_TIMER) {
        top = HUD_RACE_BADGES_TOP;
        if (gMenuMode == MENU_MODE_RENDER_PAUSE_SCREEN) {
            top -= HUD_PAUSE_RACE_SHIFT;
        }
    }
    if (game_options_get(GO_REMOVE_HUD_OVERSCAN)) {
        top -= 12;
    }
    player_stats_menu_draw_badges(badges, x, top, alpha, 2);
}

static void game_timing_format_hud_glyphs(u32 ticks, u8 *glyphs) {
    _Static_assert(GAME_TIMING_TICKS_PER_SECOND == 150, "Update the timer hundredths lookup");
    // Fifteen tick remainders per tenth, with both output glyphs stored together.
    // clang-format off
#define TIMER_HUNDREDTHS(tenth)                                             \
    { tenth, 0 }, { tenth, 0 }, { tenth, 1 }, { tenth, 2 }, { tenth, 2 },     \
    { tenth, 3 }, { tenth, 4 }, { tenth, 4 }, { tenth, 5 }, { tenth, 6 },     \
    { tenth, 6 }, { tenth, 7 }, { tenth, 8 }, { tenth, 8 }, { tenth, 9 }
    // clang-format on
    static const u8 hundredths[GAME_TIMING_TICKS_PER_SECOND][2] = {
        TIMER_HUNDREDTHS(0), TIMER_HUNDREDTHS(1), TIMER_HUNDREDTHS(2), TIMER_HUNDREDTHS(3),
        TIMER_HUNDREDTHS(4), TIMER_HUNDREDTHS(5), TIMER_HUNDREDTHS(6), TIMER_HUNDREDTHS(7),
        TIMER_HUNDREDTHS(8), TIMER_HUNDREDTHS(9),
    };
#undef TIMER_HUNDREDTHS
    u32 seconds = ticks / GAME_TIMING_TICKS_PER_SECOND;
    u32 hours = seconds / 3600;
    u32 minutes = seconds / 60 % 60;
    const u8 *fraction = hundredths[ticks % GAME_TIMING_TICKS_PER_SECOND];
    u32 place = 1;
    s32 n = 0;

    while (hours / place >= 10) {
        place *= 10;
    }
    do {
        glyphs[n++] = hours / place;
        hours %= place;
        place /= 10;
    } while (place);
    glyphs[n++] = 0xE6;
    glyphs[n++] = minutes / 10;
    glyphs[n++] = minutes % 10;
    glyphs[n++] = 0xE6;
    glyphs[n++] = seconds % 60 / 10;
    glyphs[n++] = seconds % 10;
    // Match the stats font's advancing dot. DIALOG_CHAR_PERIOD is a combining mark.
    glyphs[n++] = 0x3F;
    glyphs[n++] = fraction[0];
    glyphs[n++] = fraction[1];
    glyphs[n] = DIALOG_CHAR_TERMINATOR;
}

static void set_timer_hud_color(u8 alpha, s32 shadow) {
    gDPPipeSync(gDisplayListHead++);
    if (shadow) {
        gDPSetEnvColor(gDisplayListHead++, 0, 0, 0, 192 * alpha / 255);
    } else {
        gDPSetEnvColor(gDisplayListHead++, 255, 255, 255, alpha);
    }
}

#ifdef VERSION_US
extern u8 gDialogCharWidths[256];

static void render_standard_timer_row(s16 x, s16 y, const u8 *glyphs, s32 session) {
    s16 left = x * 4;
    s16 top = (SCREEN_HEIGHT - y - 16) * 4;
    s16 labelWidth = session ? HUD_TIMER_SESSION_WIDTH : HUD_TIMER_COURSE_WIDTH;
    s16 labelTop = session ? HUD_TIMER_SESSION_TOP : HUD_TIMER_COURSE_TOP;
    gSPTextureRectangle(gDisplayListHead++, left, top, left + labelWidth * 4, top + 16 * 4,
                        G_TX_RENDERTILE, 0, labelTop * 32, 1024, 1024);
    left += (session ? HUD_TIMER_SESSION_ADVANCE : HUD_TIMER_COURSE_ADVANCE) * 4;
    for (s32 i = 0; glyphs[i] != DIALOG_CHAR_TERMINATOR; i++) {
        u8 glyph = glyphs[i];
        u8 index = glyph;
        if (glyph >= 10) {
            index = glyph == 0x3F ? 10 : 11;
        }
        // The US font stores its glyphs rotated. Start at the last texel on each axis.
        gSPTextureRectangleFlip(gDisplayListHead++, left, top, left + 8 * 4, top + 16 * 4,
                                G_TX_RENDERTILE, sHudTimerGlyphEnds[index][0] * 32 - 1,
                                sHudTimerGlyphEnds[index][1] * 32 - 1, -1024, -1024);
        left += gDialogCharWidths[glyph] * 4;
    }
}

static void render_standard_timer_hud(u8 alpha, s16 baseline, const u8 *course, const u8 *session) {
    gSPDisplayList(gDisplayListHead++, dl_ia_text_begin);
    gDPSetTexturePersp(gDisplayListHead++, G_TP_NONE);
    gSPDisplayList(gDisplayListHead++, dl_hud_timer_load_atlas);
    for (s32 pass = 0; pass < 2; pass++) {
        s16 offset = pass == 0 ? 1 : 0;
        s16 y = baseline - offset;
        set_timer_hud_color(alpha, pass == 0);
        if (course) {
            render_standard_timer_row(160 + offset, y, course, FALSE);
            y -= 14;
        }
        if (session) {
            render_standard_timer_row(160 + offset, y, session, TRUE);
        }
    }
    gDPPipeSync(gDisplayListHead++);
    gDPSetTexturePersp(gDisplayListHead++, G_TP_PERSP);
    gSPDisplayList(gDisplayListHead++, dl_ia_text_end);
}
#endif

void game_timing_render_hud(u8 alpha, u8 badges) {
    const struct GameTimingState *state = game_timing_state();
    if (!alpha || gOptionsMenu.open || !game_options_runtime_allowed()
        || state->file != game_options_active_file()) {
        return;
    }
    render_badge_eligibility(badges, alpha);
    s32 course = state->activeCourse && game_options_get(GO_COURSE_TIMER);
    s32 session = game_options_get(GO_SESSION_TIMER);
    if ((!course && !session) || sCurrPlayMode == PLAY_MODE_PAUSED || pause_screen_blend_active()) {
        return;
    }
    // Even the largest u32 tick count needs only four hour digits. Each row fits
    // in 8 label glyphs + 4 digits + ":MM:SS.hh" + the terminator.
    static const u8 courseLabel[] = {
        ASCII_TO_DIALOG('C'), ASCII_TO_DIALOG('o'), ASCII_TO_DIALOG('u'), ASCII_TO_DIALOG('r'),
        ASCII_TO_DIALOG('s'), ASCII_TO_DIALOG('e'), DIALOG_CHAR_SPACE,
    };
    static const u8 sessionLabel[] = {
        ASCII_TO_DIALOG('S'), ASCII_TO_DIALOG('e'), ASCII_TO_DIALOG('s'), ASCII_TO_DIALOG('s'),
        ASCII_TO_DIALOG('i'), ASCII_TO_DIALOG('o'), ASCII_TO_DIALOG('n'), DIALOG_CHAR_SPACE,
    };
    u8 courseGlyphs[22], sessionGlyphs[22];
    if (course) {
        game_timing_format_hud_glyphs(state->courseTicks, courseGlyphs + sizeof(courseLabel));
    }
    if (session) {
        game_timing_format_hud_glyphs(state->sessionTicks, sessionGlyphs + sizeof(sessionLabel));
    }
    s16 baseline = game_options_get(GO_REMOVE_HUD_OVERSCAN) ? 10 : 22;
    // Center both rows on the neighboring cap timer's baseline.
    baseline += course && session ? 7 : 0;
#ifdef VERSION_US
    if (mario_character_text_style() == MARIO_TEXT_STANDARD) {
        render_standard_timer_hud(alpha, baseline, course ? courseGlyphs + sizeof(courseLabel) : NULL,
                                  session ? sessionGlyphs + sizeof(sessionLabel) : NULL);
        return;
    }
#endif
    if (course) {
        memcpy(courseGlyphs, courseLabel, sizeof(courseLabel));
    }
    if (session) {
        memcpy(sessionGlyphs, sessionLabel, sizeof(sessionLabel));
    }
    u8 courseWidths[22], sessionWidths[22];
    gSPDisplayList(gDisplayListHead++, dl_ia_text_begin);
    // Match the cap timer's down-right shadow and share each pass between rows.
    for (s32 pass = 0; pass < 2; pass++) {
        s16 offset = pass == 0 ? 1 : 0;
        s16 y = baseline;
        set_timer_hud_color(alpha, pass == 0);
        if (course) {
            print_generic_timer_string(160 + offset, y - offset, courseGlyphs, courseWidths, pass == 0);
            y -= 14;
        }
        if (session) {
            print_generic_timer_string(160 + offset, y - offset, sessionGlyphs, sessionWidths,
                                       pass == 0);
        }
    }
    gSPDisplayList(gDisplayListHead++, dl_ia_text_end);
}
