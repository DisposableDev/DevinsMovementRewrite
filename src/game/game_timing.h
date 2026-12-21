#ifndef GAME_TIMING_H
#define GAME_TIMING_H

#include <PR/ultratypes.h>
#include "course_table.h"

#define GAME_TIMING_FILES 4
#define GAME_TIMING_STARS 7
#define GAME_TIMING_BOWSER_FIGHT_SLOT 1
#define GAME_TIMING_TICKS_PER_SECOND 150u
#define GAME_TIMING_MAX_TICKS 0xFFFFFFFEu
#define GAME_TIMING_MAX_PENDING_ENEMIES 13

// Common units preserve comparisons between 25 Hz PAL and 30 Hz NTSC saves.
#define GAME_TIMING_PAL50_TICKS_PER_UPDATE 6u
#ifdef VERSION_EU
#define GAME_TIMING_TICKS_PER_UPDATE GAME_TIMING_PAL50_TICKS_PER_UPDATE
#else
#define GAME_TIMING_TICKS_PER_UPDATE 5u
#endif

// Offsets/sizes are bytes; read/write callbacks return zero on success.
typedef s32 (*GameTimingRead)(u32 offset, void *data, u32 size);
typedef s32 (*GameTimingWrite)(u32 offset, const void *data, u32 size);
// Nonzero permits writes to retired statistics banks; may retire them first.
typedef s32 (*GameTimingStorageReady)(s32 file);

enum GameTimingBadge {
    GAME_TIMING_BADGE_LEAST_COMBAT = 1 << 0,
    GAME_TIMING_BADGE_LOWEST_PICKUPS = 1 << 1,
    GAME_TIMING_BADGE_FAST_TIME = 1 << 2,
    GAME_TIMING_BADGES_ALL = (1 << 3) - 1,
    GAME_TIMING_BADGE_CROWN = 1 << 3, // Display only, never a fourth eligibility condition.
};

enum GameTimingCap {
    GAME_TIMING_CAP_OTHER,
    GAME_TIMING_CAP_WING,
    GAME_TIMING_CAP_VANISH,
};

enum GameTimingEnemy {
    GAME_TIMING_ENEMY_OTHER,
    GAME_TIMING_ENEMY_MR_I,
    GAME_TIMING_ENEMY_POKEY,
};

struct GameTimingState {
    s32 file;
    s32 course;
    s32 level;
    u32 sessionTicks;
    u32 courseTicks;
    u32 sampledFrame;
    u8 hasSampledFrame;
    u8 activeCourse;
    // Best-time eligibility stays cleared until a fresh course attempt.
    u8 eligible;
    u8 needsCourseReset;
    u8 submittedStarMask;
    u8 collectingStar;
    u8 coinValue;
    u8 redCoins;
    u8 collectedOneUp;
    u8 touchedRecoveryHeart;
    u8 rodeHoot;
    u8 mountedShells;
    u8 collectedWingCap;
    u8 collectedVanishCap;
    u8 collectedDisallowedCap;
    u8 hadCombatDamage;
    u8 bowserFight;
    u8 bowserFinished;
    u8 bowserTookDamage;
    u8 bowserThrows;
    u8 bowserBombHealth;
    u8 allowedEnemyDamage;
    u8 unfinishedEnemyCombat;
    u8 allowedEnemyDefeats;
    // Pool slot plus one, so zero is empty.
    s16 pendingEnemySlots[GAME_TIMING_MAX_PENDING_ENEMIES];
    u8 earnedBadges;
    u8 earnedBadgeCourse;
    u8 earnedBadgeStar;
};

void game_timing_init(GameTimingRead read, GameTimingWrite write, GameTimingStorageReady ready);
// Zero-based file; selection starts a fresh session, invalid indices disable it.
void game_timing_select_file(s32 file);
// Same course/level retains the attempt unless a prior exit/death requested a reset.
void game_timing_level_entered(s32 course, s32 level, s32 tainted);
// The selected file consumes each frame key even when elapsedTicks is zero.
// Taint disqualifies before deduplication. Elapsed ticks use 1/150-second units.
void game_timing_update(u32 frame, s32 file, u32 elapsedTicks, s32 tainted);
void game_timing_disqualify_file(s32 file);
void game_timing_end_course(void);
void game_timing_pause_for_star(s32 file);
void game_timing_collect_coin(s32 file, s32 value, s32 red);
void game_timing_collect_one_up(s32 file);
void game_timing_touch_recovery_heart(s32 file);
void game_timing_ride_hoot(s32 file);
void game_timing_mount_shell(s32 file);
void game_timing_collect_power_cap(s32 file, enum GameTimingCap cap);
void game_timing_note_combat_damage(s32 file);
void game_timing_note_health_loss(s32 file, s32 countsForCombat);
void game_timing_note_bowser_throw(s32 file, s32 bombHealth);
s32 game_timing_finish_bowser(s32 file, s32 pendingDamage, s32 tainted);
void game_timing_note_enemy_damage(s32 file, s32 slot, s32 ordinary, enum GameTimingEnemy enemy);
void game_timing_note_enemy_defeat(s32 file, s32 slot, enum GameTimingEnemy enemy);
void game_timing_reset_enemy_slot(s32 slot);
void game_timing_warp(s32 destination, s32 exitCourse);
// Star indices are zero-based; TRUE means the saved time or its badge changed.
s32 game_timing_collect_star(s32 file, s32 course, s32 star, s32 excluded, s32 tainted);
// Borrowed live state; later timing operations update this same object.
const struct GameTimingState *game_timing_state(void);
u32 game_timing_best(s32 file, s32 course, s32 star);
s32 game_timing_best_minimum_coins(s32 file, s32 course, s32 star);
s32 game_timing_best_least_combat(s32 file, s32 course, s32 star);
s32 game_timing_best_crown(s32 file, s32 course, s32 star);
u8 game_timing_record_badges(s32 file, s32 course, s32 star);
// Last qualifying tick of the Speedy target second, or zero for a missing target.
u32 game_timing_fast_time_target(s32 course, s32 star);
// Live HUD badges for the zero-based star slot. Ordinary missions hide the exact-100 exception.
u8 game_timing_badge_eligibility(s32 file, s32 course, s32 star, s32 tainted);
// Badges from the most recent collection matching this file, course and zero-based star.
u8 game_timing_earned_badges(s32 file, s32 course, s32 star);
// Main courses have six missions plus 100 coins; bonus courses have fewer stars.
s32 game_timing_star_count(s32 course);
s32 game_timing_record_count(s32 course);
s32 game_timing_is_bowser_course(s32 course);
// TRUE means clean/unblocked or saved/read back; failure retains dirty work.
s32 game_timing_checkpoint(s32 file);
// Copy/erase queue both-bank replacement; checkpoint performs the writes.
void game_timing_erase(s32 file);
// Readable blank files qualify; unread/unsupported source records forbid copying.
s32 game_timing_can_copy(s32 source);
void game_timing_copy(s32 source, s32 destination);
s32 game_timing_storage_failed(s32 file);
// Format 1/150-second ticks as h:mm:ss.cc, truncating fractional hundredths.
void game_timing_format(u32 ticks, char output[24]);

#endif
