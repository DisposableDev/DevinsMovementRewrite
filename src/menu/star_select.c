#include <PR/ultratypes.h>

#include "audio/external.h"
#include "behavior_data.h"
#include "engine/behavior_script.h"
#include "engine/graph_node.h"
#include "eu_translation.h"
#include "game/area.h"
#include "game/game_init.h"
#include "game/game_options_runtime.h"
#include "game/game_timing.h"
#include "game/ingame_menu.h"
#include "game/input_display.h"
#include "game/level_update.h"
#include "game/memory.h"
#include "game/object_helpers.h"
#include "game/object_list_processor.h"
#include "game/player_stats_menu.h"
#include "game/save_file.h"
#include "game/segment2.h"
#include "game/segment7.h"
#include "game/rumble_init.h"
#include "sm64.h"
#include "star_select.h"
#include "text_strings.h"
#include "game/main.h"

#define ACT_SELECTOR_MISSION_COUNT 6
#define ACT_SELECTOR_CONFIRM_DELAY 10

static struct Object *sStarSelectorModels[ACT_SELECTOR_MISSION_COUNT];

// The act the course is loaded as, affects whether some objects spawn.
static s8 sLoadedActNum;

// Number of obtained stars, excluding the coin star.
static u8 sObtainedStars;

// Total number of stars that appear in the act selector menu.
static s8 sVisibleStars;

// Act selected when the act menu is first opened.
static u8 sInitSelectedActNum;

// Index value of the act selected in the act menu.
static s8 sSelectedActIndex = 0;

// Index value of the star that is selectable in the act menu.
// Excluding the next star, it doesn't count other transparent stars.
static s8 sSelectableStarIndex = 0;

// Delay confirmation while the act selector opens.
static u8 sActSelectorMenuTimer;

/**
 * Act Selector Star Type Loop Action
 * Defines a select type for a star in the act selector.
 */
void bhv_act_selector_star_type_loop(void) {
    switch (gCurrentObject->oStarSelectorType) {
        // If a star is not selected, don't rotate or change size
        case STAR_SELECTOR_NOT_SELECTED:
            gCurrentObject->oStarSelectorSize -= 0.1f;
            if (gCurrentObject->oStarSelectorSize < 1.0f) {
                gCurrentObject->oStarSelectorSize = 1.0f;
            }
            gCurrentObject->oFaceAngleYaw = 0;
            break;
        // If a star is selected, rotate and slightly increase size
        case STAR_SELECTOR_SELECTED:
            gCurrentObject->oStarSelectorSize += 0.1f;
            if (gCurrentObject->oStarSelectorSize > 1.3f) {
                gCurrentObject->oStarSelectorSize = 1.3f;
            }
            gCurrentObject->oFaceAngleYaw += 0x800;
            break;
        // If the 100 coin star is selected, rotate
        case STAR_SELECTOR_100_COINS:
            gCurrentObject->oFaceAngleYaw += 0x800;
            break;
    }
    // Scale act selector stars depending of the type selected
    cur_obj_scale(gCurrentObject->oStarSelectorSize);
}

// Keep the projected star positions and their screen-space labels on the same layout.
static s32 sSelectorInset;

static s16 selector_model_x(s16 x) {
#ifdef WIDE
    if (gConfig.widescreen) {
        return (x * 4.0f) / 3;
    }
#endif
    return x;
}

static void render_100_coin_star(u8 stars) {
    if (stars & STAR_FLAG_ACT_100_COINS) {
        s16 x = selector_model_x(sSelectorInset ? 565 : 370);
        struct Object *star =
            spawn_object_abs_with_rot(o, 0, MODEL_STAR, bhvActSelectorStarType, x, 24, -300, 0, 0, 0);
        star->oStarSelectorSize = 0.8f;
        star->oStarSelectorType = STAR_SELECTOR_100_COINS;
    }
}

// Build the visible stars from one save snapshot and find the first unfinished mission.
void bhv_act_selector_init(void) {
    u8 stars = save_file_get_star_flags(gCurrSaveFileNum - 1, COURSE_NUM_TO_INDEX(gCurrCourseNum));

    sObtainedStars = 0;
    sVisibleStars = 0;
    sInitSelectedActNum = 0;
    for (s16 i = 0; i < ACT_SELECTOR_MISSION_COUNT; i++) {
        if (stars & (1 << i)) {
            sObtainedStars++;
            sVisibleStars = i + 1;
        } else if (sInitSelectedActNum == 0) {
            sInitSelectedActNum = i + 1;
        }
    }

    if (sInitSelectedActNum == 0) {
        sInitSelectedActNum = ACT_SELECTOR_MISSION_COUNT;
    } else {
        sSelectableStarIndex = sInitSelectedActNum - 1;
    }
    // Show every collected star, plus the first unfinished mission.
    sVisibleStars = MAX(sVisibleStars, sInitSelectedActNum);

    // At z=-300, 134 model units project to a 30-pixel step between numbers.
    for (s16 i = 0; i < sVisibleStars; i++) {
        s16 x = sSelectorInset ? 229 + (1 - sVisibleStars) * 67 + i * 134
                               : 75 - sVisibleStars * 75 + i * 152;
        s32 model = (stars & (1 << i)) ? MODEL_STAR : MODEL_TRANSPARENT_STAR;
        sStarSelectorModels[i] = spawn_object_abs_with_rot(o, 0, model, bhvActSelectorStarType,
                                                           selector_model_x(x), 248, -300, 0, 0, 0);
        sStarSelectorModels[i]->oStarSelectorSize = 1.0f;
    }
    render_100_coin_star(stars);
}

/**
 * Act Selector Loop Action
 * Handles star selector scrolling depending of what stars are
 * selectable, whenever all 6 stars are obtained or not.
 * Also handles 2 star selector types whenever the star is selected
 * or not, the types are defined in bhv_act_selector_star_type_loop.
 */
void bhv_act_selector_loop(void) {
    s8 i;
    u8 starIndexCounter;
    u8 stars = save_file_get_star_flags(gCurrSaveFileNum - 1, COURSE_NUM_TO_INDEX(gCurrCourseNum));

    if (sObtainedStars != ACT_SELECTOR_MISSION_COUNT) {
        // Sometimes, stars are not selectable even if they appear on the screen.
        // This code filters selectable and non-selectable stars.
        sSelectedActIndex = 0;
        handle_menu_scrolling(MENU_SCROLL_HORIZONTAL_DPAD, &sSelectableStarIndex, 0, sObtainedStars);
        starIndexCounter = sSelectableStarIndex;
        for (i = 0; i < sVisibleStars; i++) {
            // Can the star be selected (is it either already completed or the first non-completed
            // mission)
            if ((stars & (1 << i)) || i + 1 == sInitSelectedActNum) {
                if (starIndexCounter
                    == 0) { // We have reached the sSelectableStarIndex-th selectable star.
                    sSelectedActIndex = i;
                    break;
                }
                starIndexCounter--;
            }
        }
    } else {
        // If all stars are collected then they are all selectable.
        handle_menu_scrolling(MENU_SCROLL_HORIZONTAL_DPAD, &sSelectableStarIndex, 0, sVisibleStars - 1);
        sSelectedActIndex = sSelectableStarIndex;
    }

    // Star selector type handler
    for (i = 0; i < sVisibleStars; i++) {
        if (sSelectedActIndex == i) {
            sStarSelectorModels[i]->oStarSelectorType = STAR_SELECTOR_SELECTED;
        } else {
            sStarSelectorModels[i]->oStarSelectorType = STAR_SELECTOR_NOT_SELECTED;
        }
    }
}

/**
 * Print the course number selected with the wood rgba16 course texture.
 */
#if MULTILANG
void print_course_number(s16 language) {
#else
void print_course_number(void) {
#endif
    u8 courseNum[4];
    s16 offset = sSelectorInset ? 51 : 0;

    create_dl_translation_matrix(MENU_MTX_PUSH, 158.0f + offset, 81.0f, 0.0f);

    // Full wood texture in JP & US, lower part of it on EU
    gSPDisplayList(gDisplayListHead++, dl_menu_rgba16_wood_course);

#if MULTILANG
    // Change upper part of the wood texture depending of the language defined
    switch (language) {
        case LANGUAGE_ENGLISH:
            gSPDisplayList(gDisplayListHead++, dl_menu_texture_course_upper);
            break;
        case LANGUAGE_FRENCH:
            gSPDisplayList(gDisplayListHead++, dl_menu_texture_niveau_upper);
            break;
        case LANGUAGE_GERMAN:
            gSPDisplayList(gDisplayListHead++, dl_menu_texture_kurs_upper);
            break;
    }

    gSPDisplayList(gDisplayListHead++, dl_menu_rgba16_wood_course_end);
#endif

    gSPPopMatrix(gDisplayListHead++, G_MTX_MODELVIEW);
    gSPDisplayList(gDisplayListHead++, dl_rgba16_text_begin);
    gDPSetEnvColor(gDisplayListHead++, 255, 255, 255, 255);

    int_to_str(gCurrCourseNum, courseNum);

    if (gCurrCourseNum < 10) { // 1 digit number
        print_hud_lut_string(HUD_LUT_GLOBAL, 152 + offset, 158, courseNum);
    } else { // 2 digit number
        print_hud_lut_string(HUD_LUT_GLOBAL, 143 + offset, 158, courseNum);
    }

    gSPDisplayList(gDisplayListHead++, dl_rgba16_text_end);
}

#define ACT_NAME_X (sSelectorInset ? 211 : 163)
#define ACT_BADGE_TOP 91

static u8 act_selector_record_badges(void) {
    if (sVisibleStars == 0 || !game_options_runtime_allowed() || !game_options_get(GO_BADGE_ELIGIBILITY)
        || !game_options_get(GO_STAR_SELECT_BADGES)) {
        return 0;
    }
    return game_timing_record_badges(gCurrSaveFileNum - 1, gCurrCourseNum, sSelectedActIndex);
}

static void render_act_selector_badges(u8 badges) {
    if (!badges) {
        return;
    }

    s16 count = 0;
    for (u8 remaining = badges; remaining; remaining >>= 1) {
        count += remaining & 1;
    }
    s16 width = count * (PLAYER_STATS_BADGE_TEXTURE_SIZE + 1) - 1;
    player_stats_menu_draw_badges(badges, ACT_NAME_X - width / 2, ACT_BADGE_TOP, 255, 1);
}

/**
 * Print act selector strings, some with special checks.
 */
void print_act_selector_strings(void) {
#if MULTILANG
    unsigned char myScore[][10] = { { TEXT_MYSCORE }, { TEXT_MY_SCORE_FR }, { TEXT_MY_SCORE_DE } };
#else
    unsigned char myScore[] = { TEXT_MYSCORE };
#endif
    unsigned char starNumbers[] = { TEXT_ZERO };

#if MULTILANG
    u8 **levelNameTbl;
    u8 *currLevelName;
    u8 **actNameTbl;
#else
    u8 **levelNameTbl = segmented_to_virtual(seg2_course_name_table);
    u8 *currLevelName = segmented_to_virtual(levelNameTbl[COURSE_NUM_TO_INDEX(gCurrCourseNum)]);
    u8 **actNameTbl = segmented_to_virtual(seg2_act_name_table);
#endif
    u8 *selectedActName;
    u8 badges = act_selector_record_badges();
    s16 scoreOffset = sSelectorInset ? 41 : 0;
    s16 courseCenter = sSelectorInset ? 211 : 160;
#if !MULTILANG
    s16 lvlNameX;
    s16 actNameX;
#endif
    s8 i;
#if MULTILANG
    s16 language = eu_get_language();
#endif

    create_dl_ortho_matrix();

#if MULTILANG
    switch (language) {
        default:
        case LANGUAGE_ENGLISH:
            actNameTbl = segmented_to_virtual(act_name_table_eu_en);
            levelNameTbl = segmented_to_virtual(course_name_table_eu_en);
            break;
        case LANGUAGE_FRENCH:
            actNameTbl = segmented_to_virtual(act_name_table_eu_fr);
            levelNameTbl = segmented_to_virtual(course_name_table_eu_fr);
            break;
        case LANGUAGE_GERMAN:
            actNameTbl = segmented_to_virtual(act_name_table_eu_de);
            levelNameTbl = segmented_to_virtual(course_name_table_eu_de);
            break;
    }
    currLevelName = segmented_to_virtual(levelNameTbl[COURSE_NUM_TO_INDEX(gCurrCourseNum)]);
#endif

    // Print the coin highscore.
    gSPDisplayList(gDisplayListHead++, dl_rgba16_text_begin);
    gDPSetEnvColor(gDisplayListHead++, 255, 255, 255, 255);
    print_hud_my_score_coins(1, gCurrSaveFileNum - 1, COURSE_NUM_TO_INDEX(gCurrCourseNum),
                             155 + scoreOffset, 106);
    gSPDisplayList(gDisplayListHead++, dl_rgba16_text_end);

    gSPDisplayList(gDisplayListHead++, dl_ia_text_begin);
    gDPSetEnvColor(gDisplayListHead++, 0, 0, 0, 255);
    // Print the "MY SCORE" text if the coin score is more than 0
    if (save_file_get_course_coin_score(gCurrSaveFileNum - 1, COURSE_NUM_TO_INDEX(gCurrCourseNum))
        != 0) {
#if MULTILANG
        print_generic_string(95 + scoreOffset, 118, myScore[language]);
#else
        print_generic_string(102 + scoreOffset, 118, myScore);
#endif
    }

#if MULTILANG
    print_generic_string(get_str_x_pos_from_center(courseCenter, (currLevelName + 3), 10.0f), 33,
                         currLevelName + 3);
#else
    lvlNameX = get_str_x_pos_from_center(courseCenter, currLevelName + 3, 10.0f);
    print_generic_string(lvlNameX, 33, currLevelName + 3);
#endif

    gSPDisplayList(gDisplayListHead++, dl_ia_text_end);

#if MULTILANG
    print_course_number(language);
#else
    print_course_number();
#endif

    gSPDisplayList(gDisplayListHead++, dl_menu_ia8_text_begin);
    gDPSetEnvColor(gDisplayListHead++, 0, 0, 0, 255);
    // Print the name of the selected act.
    if (sVisibleStars != 0) {
        selectedActName = segmented_to_virtual(
            actNameTbl[COURSE_NUM_TO_INDEX(gCurrCourseNum) * 6 + sSelectedActIndex]);

#if MULTILANG
        print_menu_generic_string(get_str_x_pos_from_center(ACT_NAME_X, selectedActName, 8.0f), 81,
                                  selectedActName);
#else
        actNameX = get_str_x_pos_from_center(ACT_NAME_X, selectedActName, 8.0f);
        print_menu_generic_string(actNameX, 81, selectedActName);
#endif
    }

    // Print the numbers above each star.
    for (i = 1; i <= sVisibleStars; i++) {
        starNumbers[0] = i;
#if MULTILANG
        s16 x = 143 - sVisibleStars * 15 + i * 30;
#else
        s16 x = 139 - sVisibleStars * 17 + i * 34;
#endif
        if (sSelectorInset) {
            x = 192 - sVisibleStars * 15 + i * 30;
        }
        print_menu_generic_string(x, 38, starNumbers);
    }

    gSPDisplayList(gDisplayListHead++, dl_menu_ia8_text_end);
    render_act_selector_badges(badges);
}

/**
 * Geo function that Print act selector strings.
 */
Gfx *geo_act_selector_strings(s16 callContext, UNUSED struct GraphNode *node, UNUSED void *context) {
    if (callContext == GEO_CONTEXT_RENDER) {
        print_act_selector_strings();
    }
    return NULL;
}

// Reset the act selector before its behavior spawns the models.
s32 lvl_init_act_selector_values_and_stars(UNUSED s32 arg, UNUSED s32 unused) {
#ifdef INPUT_DISPLAY
    sSelectorInset = input_display_enabled();
#endif
    sLoadedActNum = 0;
    sVisibleStars = 0;
    sSelectedActIndex = 0;
    sActSelectorMenuTimer = 0;

    return 0;
}

/**
 * Loads act selector button actions with selected act value checks.
 * Also updates objects and returns act number selected after is chosen.
 */
s32 lvl_update_obj_and_load_act_button_actions(UNUSED s32 arg, UNUSED s32 unused) {
    if (sActSelectorMenuTimer > ACT_SELECTOR_CONFIRM_DELAY) {
        // A held through the screen confirms the currently highlighted act.
        if ((gPlayer1Controller->buttonDown & A_BUTTON)
            || (gPlayer1Controller->buttonPressed & (START_BUTTON | B_BUTTON | Z_TRIG))) {
            play_sound(SOUND_MENU_STAR_SOUND_LETS_A_GO, gGlobalSoundSource);
            queue_rumble_data(60, 70);
            queue_rumble_decay(1);
            if (sInitSelectedActNum >= sSelectedActIndex + 1) {
                sLoadedActNum = sSelectedActIndex + 1;
            } else {
                sLoadedActNum = sInitSelectedActNum;
            }
            gDialogCourseActNum = sSelectedActIndex + 1;
        }
    }

    area_update_objects();
    if (sActSelectorMenuTimer <= ACT_SELECTOR_CONFIRM_DELAY) {
        sActSelectorMenuTimer++;
    }
    return sLoadedActNum;
}
