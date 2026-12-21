#include "game_timing.h"

#include <stddef.h>
#include <string.h>
#include "level_table.h"
#include "player_stats.h"

#define TIMING_MAGIC 0x54494D31u
#define TIMING_VERSION 6u
#define TIMING_COMBAT_VERSION 5u
#define TIMING_PICKUP_VERSION 4u
#define TIMING_BOTH_BANKS_MASK 3
#define TIMING_RECORD_COUNT (COURSE_COUNT * GAME_TIMING_STARS)

struct TimingRecord {
    u32 magic;
    u32 version;
    u32 generation;
    u32 file;
    u32 count;
    u32 times[TIMING_RECORD_COUNT];
    u32 legacyChecksum; // Version 1 stored its CRC immediately after the times.
    u8 minimumCoins[COURSE_COUNT];
    u32 pickupChecksum; // Versions 2 through 4 stored their CRC here.
    u8 leastCombat[COURSE_COUNT];
    u32 combatChecksum; // Version 5 stored its CRC here.
    u8 crown[COURSE_COUNT];
    u32 checksum;
} __attribute__((aligned(16)));

_Static_assert(GAME_TIMING_FILES == PLAYER_STATS_SAVE_FILES, "Timing file layout changed");
_Static_assert(sizeof(struct TimingRecord) <= PLAYER_STATS_LEGACY_SAVE_STRIDE,
               "Times exceed the retired statistics bank");
_Static_assert(sizeof(struct TimingRecord) % 16 == 0, "Timing DMA alignment changed");

static GameTimingRead sRead;
static GameTimingWrite sWrite;
static GameTimingStorageReady sStorageReady;
static struct GameTimingState sTiming;
static u32 sBest[GAME_TIMING_FILES][TIMING_RECORD_COUNT];
static u8 sMinimumCoins[GAME_TIMING_FILES][COURSE_COUNT];
static u8 sLeastCombat[GAME_TIMING_FILES][COURSE_COUNT];
static u8 sCrown[GAME_TIMING_FILES][COURSE_COUNT];
static u32 sGeneration[GAME_TIMING_FILES];
// Latest validated/verified bank; -1 means neither bank was selected.
static s8 sSelectedBank[GAME_TIMING_FILES];
static u8 sDirty[GAME_TIMING_FILES];
// Bit 0/1 mark replacements still awaiting a verified write.
static u8 sBanksToReplace[GAME_TIMING_FILES];
// Read failures/future versions preserve readable values but block implicit writes.
static u8 sLoadBlocked[GAME_TIMING_FILES];
static u8 sSaveFailed[GAME_TIMING_FILES];
// Shared only by synchronous main-thread load/save operations.
static struct TimingRecord sScratch[2] __attribute__((aligned(16)));

static s32 valid_file(s32 file) {
    return file >= 0 && file < GAME_TIMING_FILES;
}

static s32 valid_course(s32 course) {
    return course >= COURSE_MIN && course <= COURSE_MAX && course != COURSE_CAKE_END;
}

s32 game_timing_is_bowser_course(s32 course) {
    return course >= COURSE_BITDW && course <= COURSE_BITS;
}

s32 game_timing_star_count(s32 course) {
    if (!valid_course(course)) {
        return 0;
    }
    return course <= COURSE_STAGES_MAX ? GAME_TIMING_STARS : course == COURSE_PSS ? 2 : 1;
}

s32 game_timing_record_count(s32 course) {
    return game_timing_star_count(course) + game_timing_is_bowser_course(course);
}

static u32 record_offset(s32 file, s32 bank) {
    return PLAYER_STATS_LEGACY_SRAM_OFFSET + (file * 2 + bank) * PLAYER_STATS_LEGACY_SAVE_STRIDE;
}

// Each format appended fields after the preceding checksum.
static u32 record_checksum_offset(u32 version) {
    if (version == 1) {
        return offsetof(struct TimingRecord, legacyChecksum);
    }
    if (version <= TIMING_PICKUP_VERSION) {
        return offsetof(struct TimingRecord, pickupChecksum);
    }
    if (version == TIMING_COMBAT_VERSION) {
        return offsetof(struct TimingRecord, combatChecksum);
    }
    return offsetof(struct TimingRecord, checksum);
}

static u32 record_checksum(const struct TimingRecord *record) {
    const u8 *bytes = (const u8 *) record;
    u32 crc = ~0u;
    u32 length = record_checksum_offset(record->version);
    for (u32 i = 0; i < length; i++) {
        crc ^= bytes[i];
        for (s32 bit = 0; bit < 8; bit++) {
            crc = (crc >> 1) ^ ((crc & 1) ? 0xEDB88320u : 0);
        }
    }
    return ~crc;
}

static s32 valid_record(const struct TimingRecord *record, s32 file) {
    if (record->magic != TIMING_MAGIC || (record->version < 1 || record->version > TIMING_VERSION)
        || record->file != (u32) file || record->count != TIMING_RECORD_COUNT) {
        return 0;
    }
    u32 checksum;
    memcpy(&checksum, (const u8 *) record + record_checksum_offset(record->version), sizeof(checksum));
    if (checksum != record_checksum(record)) {
        return 0;
    }
    for (s32 i = 0; i < TIMING_RECORD_COUNT; i++) {
        if (record->times[i] > GAME_TIMING_MAX_TICKS) {
            return 0;
        }
    }
    return 1;
}

void game_timing_init(GameTimingRead read, GameTimingWrite write, GameTimingStorageReady ready) {
    sRead = read;
    sWrite = write;
    sStorageReady = ready;
    memset(sBest, 0, sizeof(sBest));
    memset(sMinimumCoins, 0, sizeof(sMinimumCoins));
    memset(sLeastCombat, 0, sizeof(sLeastCombat));
    memset(sCrown, 0, sizeof(sCrown));
    memset(sGeneration, 0, sizeof(sGeneration));
    memset(sDirty, 0, sizeof(sDirty));
    memset(sBanksToReplace, 0, sizeof(sBanksToReplace));
    memset(sLoadBlocked, 0, sizeof(sLoadBlocked));
    memset(sSaveFailed, 0, sizeof(sSaveFailed));
    memset(sSelectedBank, -1, sizeof(sSelectedBank));
    memset(&sTiming, 0, sizeof(sTiming));
    sTiming.file = -1;
    for (s32 file = 0; file < GAME_TIMING_FILES; file++) {
        const struct TimingRecord *selected = NULL;
        for (s32 bank = 0; bank < 2; bank++) {
            struct TimingRecord *record = &sScratch[bank];
            if (sRead == NULL || sRead(record_offset(file, bank), record, sizeof(*record)) != 0) {
                sLoadBlocked[file] = 1;
                continue;
            }
            if (record->magic == TIMING_MAGIC && record->version > TIMING_VERSION
                && record->file == (u32) file) {
                sLoadBlocked[file] = 1;
                continue;
            }
            if (valid_record(record, file)
                && (selected == NULL || (s32) (record->generation - selected->generation) > 0)) {
                selected = record;
                sSelectedBank[file] = bank;
            }
        }
        if (selected == NULL) {
            continue;
        }
        sGeneration[file] = selected->generation;
        memcpy(sBest[file], selected->times, sizeof(sBest[file]));
        // Older formats leave unsupported badge categories at their cleared defaults.
        if (selected->version >= TIMING_PICKUP_VERSION) {
            memcpy(sMinimumCoins[file], selected->minimumCoins, sizeof(sMinimumCoins[file]));
        }
        if (selected->version >= TIMING_COMBAT_VERSION) {
            memcpy(sLeastCombat[file], selected->leastCombat, sizeof(sLeastCombat[file]));
        }
        if (selected->version == TIMING_VERSION) {
            // Earlier records could combine badges from different tied runs.
            memcpy(sCrown[file], selected->crown, sizeof(sCrown[file]));
        }
    }
}

void game_timing_select_file(s32 file) {
    memset(&sTiming, 0, sizeof(sTiming));
    sTiming.file = valid_file(file) ? file : -1;
    sTiming.needsCourseReset = 1;
}

void game_timing_disqualify_file(s32 file) {
    if (valid_file(file) && file == sTiming.file) {
        sTiming.eligible = 0;
    }
}

void game_timing_level_entered(s32 course, s32 level, s32 tainted) {
    if (!valid_file(sTiming.file)) {
        return;
    }
    if (sTiming.needsCourseReset || course != sTiming.course || level != sTiming.level) {
        sTiming.course = course;
        sTiming.level = level;
        sTiming.courseTicks = 0;
        sTiming.submittedStarMask = 0;
        sTiming.collectingStar = 0;
        sTiming.coinValue = 0;
        sTiming.redCoins = 0;
        sTiming.collectedOneUp = 0;
        sTiming.touchedRecoveryHeart = 0;
        sTiming.rodeHoot = 0;
        sTiming.mountedShells = 0;
        sTiming.collectedWingCap = 0;
        sTiming.collectedVanishCap = 0;
        sTiming.collectedDisallowedCap = 0;
        sTiming.hadCombatDamage = 0;
        sTiming.bowserFight = (course == COURSE_BITDW && level == LEVEL_BOWSER_1)
                              || (course == COURSE_BITFS && level == LEVEL_BOWSER_2)
                              || (course == COURSE_BITS && level == LEVEL_BOWSER_3);
        sTiming.bowserFinished = 0;
        sTiming.bowserTookDamage = 0;
        sTiming.bowserThrows = 0;
        sTiming.bowserBombHealth = 0;
        sTiming.allowedEnemyDamage = 0;
        sTiming.unfinishedEnemyCombat = 0;
        sTiming.allowedEnemyDefeats = 0;
        memset(sTiming.pendingEnemySlots, 0, sizeof(sTiming.pendingEnemySlots));
        sTiming.activeCourse = valid_course(course);
        // The course-complete screen opens after Mario returns to the castle.
        if (sTiming.activeCourse) {
            sTiming.earnedBadges = 0;
        }
        sTiming.eligible = sTiming.activeCourse && !tainted;
        sTiming.needsCourseReset = 0;
    } else if (tainted) {
        sTiming.eligible = 0;
    }
}

void game_timing_end_course(void) {
    sTiming.activeCourse = 0;
    sTiming.eligible = 0;
    sTiming.needsCourseReset = 1;
}

void game_timing_warp(s32 destination, s32 exitCourse) {
    if (exitCourse || destination != sTiming.level) {
        game_timing_end_course();
    }
}

static u32 advance_ticks(u32 ticks, u32 elapsedTicks) {
    return elapsedTicks > GAME_TIMING_MAX_TICKS - ticks ? GAME_TIMING_MAX_TICKS : ticks + elapsedTicks;
}

void game_timing_update(u32 frame, s32 file, u32 elapsedTicks, s32 tainted) {
    if (file != sTiming.file) {
        return;
    }
    // Paused/repeated samples still disqualify the current attempt.
    if (tainted) {
        game_timing_disqualify_file(file);
    }
    if (!valid_file(file) || (sTiming.hasSampledFrame && frame == sTiming.sampledFrame)) {
        return;
    }
    sTiming.sampledFrame = frame;
    sTiming.hasSampledFrame = 1;
    if (!elapsedTicks) {
        return;
    }
    sTiming.collectingStar = 0;
    sTiming.sessionTicks = advance_ticks(sTiming.sessionTicks, elapsedTicks);
    if (sTiming.activeCourse && !sTiming.bowserFinished) {
        sTiming.courseTicks = advance_ticks(sTiming.courseTicks, elapsedTicks);
        if (sTiming.courseTicks == GAME_TIMING_MAX_TICKS) {
            sTiming.eligible = 0;
        }
    }
}

// Object callbacks still run after Mario grabs a star. Resume on the next playable tick.
void game_timing_pause_for_star(s32 file) {
    if (sTiming.activeCourse && file == sTiming.file) {
        sTiming.collectingStar = 1;
    }
}

static s32 tracking_badges(s32 file) {
    return sTiming.activeCourse && file == sTiming.file && !sTiming.collectingStar
           && !sTiming.bowserFinished;
}

void game_timing_collect_coin(s32 file, s32 value, s32 red) {
    if (!tracking_badges(file) || value <= 0) {
        return;
    }

    // Above 100, Lowest Pickups is lost for the visit. Cap before adding to avoid overflow.
    sTiming.coinValue = value >= 101 - sTiming.coinValue ? 101 : sTiming.coinValue + value;
    if (red && sTiming.redCoins < 9) {
        sTiming.redCoins++;
    }
}

void game_timing_collect_one_up(s32 file) {
    if (tracking_badges(file)) {
        sTiming.collectedOneUp = 1;
    }
}

void game_timing_touch_recovery_heart(s32 file) {
    if (tracking_badges(file)) {
        sTiming.touchedRecoveryHeart = 1;
    }
}

void game_timing_ride_hoot(s32 file) {
    if (tracking_badges(file)) {
        sTiming.rodeHoot = 1;
    }
}

void game_timing_mount_shell(s32 file) {
    if (sTiming.course == COURSE_SL && tracking_badges(file) && sTiming.mountedShells < 2) {
        sTiming.mountedShells++;
    }
}

void game_timing_collect_power_cap(s32 file, enum GameTimingCap cap) {
    if (!tracking_badges(file)) {
        return;
    }
    if (cap == GAME_TIMING_CAP_WING && !sTiming.collectedWingCap) {
        sTiming.collectedWingCap = 1;
    } else if (cap == GAME_TIMING_CAP_VANISH && !sTiming.collectedVanishCap) {
        sTiming.collectedVanishCap = 1;
    } else {
        sTiming.collectedDisallowedCap = 1;
    }
}

void game_timing_note_combat_damage(s32 file) {
    if (tracking_badges(file)) {
        sTiming.hadCombatDamage = 1;
    }
}

void game_timing_note_health_loss(s32 file, s32 countsForCombat) {
    if (tracking_badges(file)) {
        if (countsForCombat) {
            sTiming.hadCombatDamage = 1;
        }
        if (sTiming.bowserFight) {
            sTiming.bowserTookDamage = 1;
        }
    }
}

void game_timing_note_bowser_throw(s32 file, s32 bombHealth) {
    if (!tracking_badges(file) || !sTiming.bowserFight || bombHealth <= 0) {
        return;
    }
    // Capture health before the first release can hit a bomb.
    if (sTiming.bowserThrows == 0) {
        sTiming.bowserBombHealth = bombHealth;
    }
    if (sTiming.bowserThrows < 255) {
        sTiming.bowserThrows++;
    }
}

static s32 combat_defeat_limit(s32 course) {
    switch (course) {
        case COURSE_BBH:
            return 10;
        case COURSE_HMC:
        case COURSE_THI:
            return 2;
        case COURSE_SSL:
            return 3;
        case COURSE_SL:
            return GAME_TIMING_MAX_PENDING_ENEMIES;
        default:
            return 0;
    }
}

static s32 enemy_qualifies_for_allowance(enum GameTimingEnemy enemy) {
    return sTiming.course == COURSE_BBH || sTiming.course == COURSE_SL || sTiming.course == COURSE_THI
           || (sTiming.course == COURSE_HMC && enemy == GAME_TIMING_ENEMY_MR_I)
           || (sTiming.course == COURSE_SSL && enemy == GAME_TIMING_ENEMY_POKEY);
}

void game_timing_note_enemy_damage(s32 file, s32 slot, s32 ordinary, enum GameTimingEnemy enemy) {
    if (!tracking_badges(file)) {
        return;
    }
    if (!enemy_qualifies_for_allowance(enemy)) {
        sTiming.hadCombatDamage |= ordinary != 0;
        return;
    }
    sTiming.allowedEnemyDamage |= ordinary != 0;
    s16 *empty = NULL;
    for (s32 i = 0; i < GAME_TIMING_MAX_PENDING_ENEMIES; i++) {
        s16 *pending = &sTiming.pendingEnemySlots[i];
        if (*pending == slot + 1) {
            return;
        }
        if (*pending == 0 && empty == NULL) {
            empty = pending;
        }
    }
    if (empty != NULL) {
        *empty = slot + 1;
    } else {
        sTiming.unfinishedEnemyCombat = 1;
    }
}

static s32 remove_pending_enemy(s32 slot) {
    for (s32 i = 0; i < GAME_TIMING_MAX_PENDING_ENEMIES; i++) {
        if (sTiming.pendingEnemySlots[i] == slot + 1) {
            sTiming.pendingEnemySlots[i] = 0;
            return 1;
        }
    }
    return 0;
}

void game_timing_note_enemy_defeat(s32 file, s32 slot, enum GameTimingEnemy enemy) {
    s32 limit = combat_defeat_limit(sTiming.course);
    if (!limit || !tracking_badges(file)) {
        return;
    }
    if (!enemy_qualifies_for_allowance(enemy)) {
        sTiming.hadCombatDamage = 1;
        return;
    }
    remove_pending_enemy(slot);
    if (sTiming.allowedEnemyDefeats <= limit) {
        sTiming.allowedEnemyDefeats++;
    }
}

void game_timing_reset_enemy_slot(s32 slot) {
    if (sTiming.activeCourse && combat_defeat_limit(sTiming.course) && remove_pending_enemy(slot)) {
        // The replacement object cannot finish the original enemy's defeat.
        sTiming.unfinishedEnemyCombat = 1;
    }
}

// SM64.com Fastest Star Times, January 15, 2009:
// https://www.sm64.com/fasteststartimes.html
// Targets are in 150 Hz timer ticks. Whole-second-only entries match the
// archive's rule of truncating fractional seconds.
static const u16 sGoldTimeTargets[COURSE_CAKE_END][GAME_TIMING_STARS] = {
    [COURSE_BOB] = { 7170, 11940, 3015, 7755, 4920, 2099, 20745 },
    [COURSE_WF] = { 4335, 2190, 1590, 4305, 1845, 18 * GAME_TIMING_TICKS_PER_SECOND, 7890 },
    [COURSE_JRB] = { 7995, 5220, 6135, 8790, 2220, 2940, 16515 },
    [COURSE_CCM] = { 3810, 2790, 7590, 6270, 5415, 14 * GAME_TIMING_TICKS_PER_SECOND, 8535 },
    [COURSE_BBH] = { 8985, 5190, 1740, 8670, 4185, 4245, 13035 },
    [COURSE_HMC] = { 26 * GAME_TIMING_TICKS_PER_SECOND, 9045, 3870, 4185, 1680, 2325, 18975 },
    [COURSE_LLL] = { 2805, 3720, 2145, 1860, 3450, 3149, 11250 },
    [COURSE_SSL] = { 2445, 1020, 4095, 7935, 8955, 7349, 21075 },
    [COURSE_DDD] = { 5160, 4785, 21915, 5715, 2190, 6585, 23730 },
    [COURSE_SL] = { 1395, 1875, 855, 2070, 5085, 2955, 20699 },
    [COURSE_WDW] = { 1875, 2295, 5820, 3420, 10049, 6899, 11355 },
    [COURSE_TTM] = { 2790, 7770, 3855, 1485, 2535, 1575, 12990 },
    [COURSE_THI] = { 3540, 3240, 7035, 3135, 4680, 7350, 15870 },
    [COURSE_TTC] = { 1590, 1995, 1275, 4035, 2685, 2190, 11205 },
    [COURSE_RR] = { 3135, 17130, 3630, 1890, 2085, 5010, 12240 },
    [COURSE_TOTWC] = { 2940 },
    [COURSE_VCUTM] = { 4755 },
    [COURSE_COTMC] = { 3135 },
    [COURSE_PSS] = { 25 * GAME_TIMING_TICKS_PER_SECOND, 21 * GAME_TIMING_TICKS_PER_SECOND },
    [COURSE_SA] = { 6360 },
    [COURSE_WMOTR] = { 9899 },
    [COURSE_BITDW] = { 7875, [GAME_TIMING_BOWSER_FIGHT_SLOT] = 120 * GAME_TIMING_TICKS_PER_SECOND },
    [COURSE_BITFS] = { 10860, [GAME_TIMING_BOWSER_FIGHT_SLOT] = 180 * GAME_TIMING_TICKS_PER_SECOND },
    [COURSE_BITS] = { 11370, [GAME_TIMING_BOWSER_FIGHT_SLOT] = 300 * GAME_TIMING_TICKS_PER_SECOND },
};

u32 game_timing_fast_time_target(s32 course, s32 star) {
    if (star < 0 || star >= game_timing_record_count(course)) {
        return 0;
    }
    // Include the entire benchmark second without rounding the recorded time.
    u32 ticks = sGoldTimeTargets[course][star];
    return ticks ? (ticks / GAME_TIMING_TICKS_PER_SECOND + 1) * GAME_TIMING_TICKS_PER_SECOND - 1 : 0;
}

static s32 minimum_coins_met(s32 course, s32 star, s32 inProgress) {
    static const u8 redCoinRows[COURSE_STAGES_MAX + 1] = {
        [COURSE_BOB] = 1 << 3, [COURSE_WF] = 1 << 3,  [COURSE_JRB] = 1 << 3, [COURSE_CCM] = 1 << 3,
        [COURSE_BBH] = 1 << 3, [COURSE_HMC] = 1 << 1, [COURSE_LLL] = 1 << 2, [COURSE_SSL] = 1 << 4,
        [COURSE_DDD] = 1 << 2, [COURSE_SL] = 1 << 4,  [COURSE_WDW] = 1 << 4, [COURSE_TTM] = 1 << 2,
        [COURSE_THI] = 1 << 4, [COURSE_TTC] = 1 << 5, [COURSE_RR] = 1 << 2,
    };
    static const u8 allowances[COURSE_STAGES_MAX + 1][GAME_TIMING_STARS] = {
        [COURSE_BOB] = { [4] = 10, [5] = 2 },
        [COURSE_CCM] = { [0] = 1, [2] = 1 },
        [COURSE_SSL] = { [5] = 5 },
    };

    if (sTiming.coinValue > 100) {
        return 0;
    }
    s32 redCoinStar =
        course > COURSE_STAGES_MAX ? course != COURSE_PSS : (redCoinRows[course] & (1 << star)) != 0;
    if (redCoinStar && (sTiming.redCoins > 8 || (!inProgress && sTiming.redCoins != 8))) {
        return 0;
    }

    // Only red-coin missions preview the exact-100 exception on the HUD.
    if (inProgress && redCoinStar && course <= COURSE_STAGES_MAX) {
        return sTiming.coinValue + 2 * (8 - sTiming.redCoins) <= 100;
    }
    if (!inProgress && sTiming.coinValue == 100) {
        return 1;
    }
    if (redCoinStar) {
        return sTiming.coinValue == 2 * sTiming.redCoins;
    }
    if (star == GAME_TIMING_STARS - 1) {
        return inProgress;
    }
    if (course > COURSE_STAGES_MAX) {
        return sTiming.coinValue == 0;
    }
    // Only a red-coin star collected on this visit exempts its eight reds.
    if (sTiming.redCoins != 0
        && (sTiming.redCoins != 8 || !(sTiming.submittedStarMask & redCoinRows[course]))) {
        return 0;
    }
    return sTiming.coinValue - 2 * sTiming.redCoins <= allowances[course][star];
}

static s32 qualifies_lowest_pickups(s32 course, s32 star, s32 inProgress) {
    if (course == COURSE_SL && star == 4 && sTiming.mountedShells > 1) {
        return 0;
    }
    s32 allowsWingCap = course == COURSE_WMOTR || (course == COURSE_SSL && star == 4)
                        || (course == COURSE_BOB && (star == 4 || star == GAME_TIMING_STARS - 1));
    s32 allowsVanishCap =
        ((course == COURSE_BBH || course == COURSE_DDD || course == COURSE_WDW) && star == 5)
        || (course == COURSE_SL && (star == 5 || star == GAME_TIMING_STARS - 1));
    return !sTiming.collectedOneUp && !sTiming.touchedRecoveryHeart && !sTiming.rodeHoot
           && !sTiming.collectedDisallowedCap && (!sTiming.collectedWingCap || allowsWingCap)
           && (!sTiming.collectedVanishCap || allowsVanishCap)
           && minimum_coins_met(course, star, inProgress);
}

static s32 qualifies_least_combat(s32 course, s32 star, s32 inProgress) {
    if (sTiming.hadCombatDamage) {
        return 0;
    }
    s32 limit = star == GAME_TIMING_STARS - 1 ? combat_defeat_limit(course) : 0;
    if (limit == 0) {
        return !sTiming.allowedEnemyDamage;
    }
    s32 committed = sTiming.allowedEnemyDefeats;
    for (s32 i = 0; i < GAME_TIMING_MAX_PENDING_ENEMIES; i++) {
        s32 pending = sTiming.pendingEnemySlots[i] != 0;
        if (pending && !inProgress) {
            return 0;
        }
        committed += pending;
    }
    return !sTiming.unfinishedEnemyCombat && committed <= limit;
}

static u8 attempt_badges(s32 course, s32 star, s32 inProgress) {
    u32 target = game_timing_fast_time_target(course, star);
    u8 badges = target && sTiming.courseTicks <= target ? GAME_TIMING_BADGE_FAST_TIME : 0;
    if (sTiming.bowserFight) {
        if (!sTiming.bowserTookDamage) {
            badges |= GAME_TIMING_BADGE_LEAST_COMBAT;
        }
        if (sTiming.bowserThrows <= sTiming.bowserBombHealth) {
            badges |= GAME_TIMING_BADGE_LOWEST_PICKUPS;
        }
        return badges;
    }
    badges |= qualifies_least_combat(course, star, inProgress) ? GAME_TIMING_BADGE_LEAST_COMBAT : 0;
    badges |= qualifies_lowest_pickups(course, star, inProgress) ? GAME_TIMING_BADGE_LOWEST_PICKUPS : 0;
    return badges;
}

static s32 valid_attempt_slot(s32 course, s32 star) {
    if (star < 0 || star >= game_timing_record_count(course)) {
        return 0;
    }
    return !game_timing_is_bowser_course(course)
           || sTiming.bowserFight == (star == GAME_TIMING_BOWSER_FIGHT_SLOT);
}

u8 game_timing_badge_eligibility(s32 file, s32 course, s32 star, s32 tainted) {
    if (!valid_file(file) || file != sTiming.file || course != sTiming.course || !sTiming.activeCourse
        || !sTiming.eligible || tainted || sTiming.bowserFinished || !valid_attempt_slot(course, star)
        || (sTiming.submittedStarMask & (1 << star))) {
        return 0;
    }

    return attempt_badges(course, star, 1);
}

s32 game_timing_collect_star(s32 file, s32 course, s32 star, s32 excluded, s32 tainted) {
    sTiming.earnedBadges = 0;
    if (tainted) {
        game_timing_disqualify_file(file);
    }
    if (!valid_file(file) || file != sTiming.file || !valid_course(course) || course != sTiming.course
        || !sTiming.activeCourse || !sTiming.eligible || sTiming.courseTicks == 0 || excluded
        || sTiming.bowserFinished || !valid_attempt_slot(course, star)
        || (sTiming.submittedStarMask & (1 << star))) {
        return 0;
    }
    // A collection consumes its visit allowance even when it does not improve the best.
    sTiming.submittedStarMask |= 1 << star;
    sTiming.earnedBadgeCourse = course;
    sTiming.earnedBadgeStar = star;
    sTiming.earnedBadges = attempt_badges(course, star, 0);
    s32 index = course - COURSE_MIN;
    u32 *best = &sBest[file][index * GAME_TIMING_STARS + star];
    s32 improved = *best == 0 || sTiming.courseTicks < *best;
    u8 *pickupBadges = &sMinimumCoins[file][index];
    u8 *combatBadges = &sLeastCombat[file][index];
    u8 *crowns = &sCrown[file][index];
    s32 qualifiesCrown = sTiming.earnedBadges == GAME_TIMING_BADGES_ALL;
    u8 bit = 1 << star;
    s32 qualifiesPickups = (sTiming.earnedBadges & GAME_TIMING_BADGE_LOWEST_PICKUPS) != 0;
    s32 qualifiesCombat = (sTiming.earnedBadges & GAME_TIMING_BADGE_LEAST_COMBAT) != 0;
    // Badges accumulate across visits. Only a single qualifying attempt earns the crown.
    if (improved || (qualifiesPickups && !(*pickupBadges & bit))
        || (qualifiesCombat && !(*combatBadges & bit)) || (qualifiesCrown && !(*crowns & bit))) {
        if (improved) {
            *best = sTiming.courseTicks;
        }
        *pickupBadges |= qualifiesPickups ? bit : 0;
        *combatBadges |= qualifiesCombat ? bit : 0;
        *crowns |= qualifiesCrown ? bit : 0;
        sDirty[file] = 1;
        return 1;
    }
    return 0;
}

s32 game_timing_finish_bowser(s32 file, s32 pendingDamage, s32 tainted) {
    if (!tracking_badges(file) || !sTiming.bowserFight) {
        return 0;
    }
    if (pendingDamage) {
        sTiming.bowserTookDamage = 1;
    }
    s32 recorded =
        game_timing_collect_star(file, sTiming.course, GAME_TIMING_BOWSER_FIGHT_SLOT, 0, tainted);
    sTiming.bowserFinished = 1;
    return recorded;
}

u8 game_timing_earned_badges(s32 file, s32 course, s32 star) {
    return file == sTiming.file && course == sTiming.earnedBadgeCourse
                   && star == sTiming.earnedBadgeStar
               ? sTiming.earnedBadges
               : 0;
}

const struct GameTimingState *game_timing_state(void) {
    return &sTiming;
}

u32 game_timing_best(s32 file, s32 course, s32 star) {
    return valid_file(file) && valid_course(course) && star >= 0 && star < GAME_TIMING_STARS
               ? sBest[file][(course - COURSE_MIN) * GAME_TIMING_STARS + star]
               : 0;
}

s32 game_timing_best_minimum_coins(s32 file, s32 course, s32 star) {
    return game_timing_best(file, course, star)
           && (sMinimumCoins[file][course - COURSE_MIN] & (1 << star));
}

s32 game_timing_best_crown(s32 file, s32 course, s32 star) {
    return game_timing_best(file, course, star) && (sCrown[file][course - COURSE_MIN] & (1 << star));
}

s32 game_timing_best_least_combat(s32 file, s32 course, s32 star) {
    return game_timing_best(file, course, star)
           && (sLeastCombat[file][course - COURSE_MIN] & (1 << star));
}

u8 game_timing_record_badges(s32 file, s32 course, s32 star) {
    u32 ticks = game_timing_best(file, course, star);
    if (!ticks) {
        return 0;
    }

    u8 row = 1 << star;
    s32 courseIndex = course - COURSE_MIN;
    if (sCrown[file][courseIndex] & row) {
        return GAME_TIMING_BADGE_CROWN;
    }

    u8 badges = 0;
    if (sLeastCombat[file][courseIndex] & row) {
        badges |= GAME_TIMING_BADGE_LEAST_COMBAT;
    }
    if (sMinimumCoins[file][courseIndex] & row) {
        badges |= GAME_TIMING_BADGE_LOWEST_PICKUPS;
    }
    if (ticks <= game_timing_fast_time_target(course, star)) {
        badges |= GAME_TIMING_BADGE_FAST_TIME;
    }
    return badges;
}

s32 game_timing_checkpoint(s32 file) {
    if (!valid_file(file)) {
        return 0;
    }
    if (!sDirty[file]) {
        return !sLoadBlocked[file] && !sSaveFailed[file];
    }
    if (sLoadBlocked[file] || sRead == NULL || sWrite == NULL || sStorageReady == NULL
        || !sStorageReady(file)) {
        sSaveFailed[file] = 1;
        return 0;
    }
    struct TimingRecord *record = &sScratch[0];
    struct TimingRecord *verify = &sScratch[1];
    if (sSelectedBank[file] < 0) {
        sBanksToReplace[file] = TIMING_BOTH_BANKS_MASK;
    }
    do {
        s32 bank = sSelectedBank[file] == 0 ? 1 : 0;
        memset(record, 0, sizeof(*record));
        record->magic = TIMING_MAGIC;
        record->version = TIMING_VERSION;
        record->generation = sGeneration[file] + 1;
        record->file = file;
        record->count = TIMING_RECORD_COUNT;
        memcpy(record->times, sBest[file], sizeof(sBest[file]));
        memcpy(record->minimumCoins, sMinimumCoins[file], sizeof(sMinimumCoins[file]));
        memcpy(record->leastCombat, sLeastCombat[file], sizeof(sLeastCombat[file]));
        memcpy(record->crown, sCrown[file], sizeof(sCrown[file]));
        record->checksum = record_checksum(record);
        if (sWrite(record_offset(file, bank), record, sizeof(*record)) != 0
            || sRead(record_offset(file, bank), verify, sizeof(*verify)) != 0
            || memcmp(record, verify, sizeof(*record)) != 0) {
            sSaveFailed[file] = 1;
            return 0;
        }
        sGeneration[file] = record->generation;
        sSelectedBank[file] = bank;
        sBanksToReplace[file] &= ~(1 << bank);
    } while (sBanksToReplace[file]);
    sDirty[file] = 0;
    sSaveFailed[file] = 0;
    return 1;
}

static void mark_times_replaced(s32 file) {
    sDirty[file] = 1;
    sBanksToReplace[file] = TIMING_BOTH_BANKS_MASK;
    sLoadBlocked[file] = 0;
    if (file == sTiming.file) {
        game_timing_select_file(-1);
    }
}

void game_timing_erase(s32 file) {
    if (valid_file(file)) {
        memset(sBest[file], 0, sizeof(sBest[file]));
        memset(sMinimumCoins[file], 0, sizeof(sMinimumCoins[file]));
        memset(sLeastCombat[file], 0, sizeof(sLeastCombat[file]));
        memset(sCrown[file], 0, sizeof(sCrown[file]));
        mark_times_replaced(file);
    }
}

s32 game_timing_can_copy(s32 source) {
    return valid_file(source) && !sLoadBlocked[source];
}

void game_timing_copy(s32 source, s32 destination) {
    if (!game_timing_can_copy(source) || !valid_file(destination) || source == destination) {
        return;
    }
    memcpy(sBest[destination], sBest[source], sizeof(sBest[destination]));
    memcpy(sMinimumCoins[destination], sMinimumCoins[source], sizeof(sMinimumCoins[destination]));
    memcpy(sLeastCombat[destination], sLeastCombat[source], sizeof(sLeastCombat[destination]));
    memcpy(sCrown[destination], sCrown[source], sizeof(sCrown[destination]));
    mark_times_replaced(destination);
}

s32 game_timing_storage_failed(s32 file) {
    return valid_file(file) && (sLoadBlocked[file] || sSaveFailed[file]);
}

void game_timing_format(u32 ticks, char output[24]) {
    u32 seconds = ticks / GAME_TIMING_TICKS_PER_SECOND;
    u32 hours = seconds / 3600;
    u32 minutes = seconds / 60 % 60;
    u32 fraction = ticks % GAME_TIMING_TICKS_PER_SECOND * 100 / GAME_TIMING_TICKS_PER_SECOND;
    char digits[10];
    s32 count = 0;
    do {
        digits[count++] = '0' + hours % 10;
        hours /= 10;
    } while (hours);
    char *p = output;
    while (count) {
        *p++ = digits[--count];
    }
    *p++ = ':';
    *p++ = '0' + minutes / 10;
    *p++ = '0' + minutes % 10;
    *p++ = ':';
    *p++ = '0' + seconds % 60 / 10;
    *p++ = '0' + seconds % 10;
    *p++ = '.';
    *p++ = '0' + fraction / 10;
    *p++ = '0' + fraction % 10;
    *p = '\0';
}
