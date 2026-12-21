#include <ultra64.h>
#include "sm64.h"
#include "small_data.h"
#include "heap.h"
#include "load.h"
#include "data.h"
#include "seqplayer.h"
#include "external.h"
#include "playback.h"
#include "synthesis.h"
#include "debugger/assert.h"
#include "game/debug.h"
#include "game/area.h"
#include "game/emutest.h"
#include "game/main.h"
#include "game/profiling.h"
#include "game/level_update.h"
#include "game/object_list_processor.h"
#include "game/camera.h"
#include "game/mario_character.h"
#include "game/jrb_simpleflips.h"
#include "game/rumble_init.h"
#include "game/game_options_audio.h"
#include "game/game_options_runtime.h"
#include "options_output.h"
#include "engine/math_util.h"
#include "seq_ids.h"
#include "dialog_ids.h"

#include "config/config_audio.h"

// N.B. sound banks are different from the audio banks referred to in other
// files. We should really fix our naming to be less ambiguous...
#define MAX_BACKGROUND_MUSIC_QUEUE_SIZE 6
#define MAX_CHANNELS_PER_SOUND_BANK 1

#define SAMPLES_TO_OVERPRODUCE 0x10
#define EXTRA_BUFFERED_AI_SAMPLES_TARGET 0x40

struct Sound {
    s32 soundBits;
    f32 *position;
    s16 rumbleTime;
    s16 rumbleLevel;
}; // size = 0xC

struct ChannelVolumeScaleFade {
    f32 velocity;
    u8 target;
    f32 current;
    u16 remainingFrames;
}; // size = 0x10

struct SoundCharacteristics {
    f32 *x;
    f32 *y;
    f32 *z;
    f32 distance;
    u32 priority;
    u32 soundBits; // packed bits, same as first arg to play_sound
    u8 soundStatus;
    u8 freshness;
    u8 prev;
    u8 next;
    s16 rumbleTime;
    s16 rumbleLevel;
}; // size = 0x20

// Also the number of frames a discrete sound can be in the WAITING state before being deleted
#define SOUND_MAX_FRESHNESS 10

// data
#if defined(VERSION_EU) || defined(VERSION_SH)
// moved to bss in data.c
s32 gAudioErrorFlags2 = 0;
#else
s32 gAudioErrorFlags = 0;
#endif
s32 sGameLoopTicked = 0;

// Dialog sounds
// The US difference is the sound for DIALOG_037 ("I win! You lose! Ha ha ha ha!
// You're no slouch, but I'm a better sledder! Better luck next time!"), spoken
// by Koopa instead of the penguin in JP.

enum DialogSpeakers {
    UKIKI,
    TUXIE,
    BOWS1, // Bowser Intro / Doors Laugh
    KOOPA,
    KBOMB,
    BOO,
    BOMB,
    BOWS2, // Bowser Battle Laugh
    GRUNT,
    WIGLR,
    YOSHI
};

#define _ 0xFF

// Keep the vanilla positional speaker table layout.
// clang-format off
u8 sDialogSpeaker[] = {
    //       0      1      2      3      4      5      6      7      8      9
    /* 0*/ _,     BOMB,  BOMB,  BOMB,  BOMB,  KOOPA, KOOPA, KOOPA, _,     KOOPA,
    /* 1*/ _,     _,     _,     _,     _,     _,     _,     KBOMB, _,     _,
    /* 2*/ _,     BOWS1, BOWS1, BOWS1, BOWS1, BOWS1, BOWS1, BOWS1, BOWS1, BOWS1,
    /* 3*/ _,     _,     _,     _,     _,     _,     _,     TUXIE, _,     _,
    /* 4*/ _,     KOOPA, _,     _,     _,     _,     _,     BOMB,  _,     _,
    /* 5*/ _,     _,     _,     _,     _,     TUXIE, TUXIE, TUXIE, TUXIE, TUXIE,
    /* 6*/ _,     _,     _,     _,     _,     _,     _,     BOWS2, _,     _,
    /* 7*/ _,     _,     _,     _,     _,     _,     _,     _,     _,     UKIKI,
    /* 8*/ UKIKI, _,     _,     _,     _,     BOO,   _,     _,     _,     _,
    /* 9*/ BOWS2, _,     BOWS2, BOWS2, _,     _,     _,     _,     BOO,   BOO,
    /*10*/ UKIKI, UKIKI, _,     _,     _,     BOMB,  BOMB,  BOO,   BOO,   _,
    /*11*/ _,     _,     _,     _,     GRUNT, GRUNT, KBOMB, GRUNT, GRUNT, _,
    /*12*/ _,     _,     _,     _,     _,     _,     _,     _,     KBOMB, _,
    /*13*/ _,     _,     TUXIE, _,     _,     _,     _,     _,     _,     _,
    /*14*/ _,     _,     _,     _,     _,     _,     _,     _,     _,     _,
    /*15*/ WIGLR, WIGLR, WIGLR, _,     _,     _,     _,     _,     _,     _,
    /*16*/ _,     YOSHI, _,     _,     _,     _,     _,     _,     WIGLR, _,
    /*17*/ _,     _, // SimpleFlips sign and Toad
    [DIALOG_SIMPLEFLIPS_MIPS] = _,
#define SIMPLEFLIPS_MESSAGE(read, text) [DIALOG_SIMPLEFLIPS_READ_##read] = _,
#include "simpleflips_messages.inc.h"
#undef SIMPLEFLIPS_MESSAGE
    [DIALOG_SIMPLEFLIPS_MOTOS] = _,
    [DIALOG_YOSHI_CREDIT] = _,
    [DIALOG_CASTLE_SECRET_HOME] = _,
    [DIALOG_CASTLE_SECRET_OW] = _,
    [DIALOG_CASTLE_SECRET_WHY] = _,
    [DIALOG_CASTLE_SECRET_AWAY] = _,
    [DIALOG_CASTLE_SECRET_COMPLETE] = _,
    [DIALOG_PHYSICS_LAB_WELCOME_COMPLETE] = _,
    [DIALOG_PHYSICS_LAB_WELCOME_EARLY] = _,
    [DIALOG_CASTLE_BOARD_INTRUDER] = _,
    [DIALOG_CASTLE_LOBBY_FLOOR_SIGN] = _,
    [DIALOG_CASTLE_LOBBY_UNEARNED_ENDING] = _,
    [DIALOG_CASTLE_LOBBY_DEBUG_STARS] = _,
    [DIALOG_CASTLE_LOBBY_PEACH] = _,
    [DIALOG_CASTLE_LOBBY_BOBOMB] = _,
    [DIALOG_CASTLE_LOBBY_KOOPA] = _,
    [DIALOG_CASTLE_LOBBY_SIGN] = _,
    [DIALOG_CASTLE_LOBBY_BOWSER] = _,
    [DIALOG_CASTLE_LOBBY_PIRANHA] = _,
    [DIALOG_CASTLE_LOBBY_MOTOS_NEW] = _,
    [DIALOG_CASTLE_LOBBY_MOTOS_KNOWN] = _,
    [DIALOG_CASTLE_LOBBY_TOAD] = _,
    [DIALOG_CASTLE_LOBBY_PEACH_FINALE] = _,
    [DIALOG_CASTLE_LOBBY_MIPS] = _,
    [DIALOG_PHYSICS_LAB_HIDDEN_SIGN] = _,
    [DIALOG_BOWSER_1_TENTH_DEFEAT] = BOWS2,
    [DIALOG_BOWSER_2_TENTH_DEFEAT] = BOWS2,
    [DIALOG_BOWSER_3_TENTH_DEFEAT] = BOWS2,
};
// clang-format on
#undef _
STATIC_ASSERT(ARRAY_COUNT(sDialogSpeaker) == DIALOG_COUNT,
              "change this array if you are adding dialogs");

s32 sDialogSpeakerVoice[] = {
    SOUND_OBJ_UKIKI_CHATTER_LONG,
    SOUND_OBJ_BIG_PENGUIN_YELL,
    SOUND_OBJ_BOWSER_INTRO_LAUGH,
    SOUND_OBJ_KOOPA_TALK,
    SOUND_OBJ_KING_BOBOMB_TALK,
    SOUND_OBJ_BOO_LAUGH_LONG,
    SOUND_OBJ_BOBOMB_BUDDY_TALK,
    SOUND_OBJ_BOWSER_LAUGH,
    SOUND_OBJ2_BOSS_DIALOG_GRUNT,
    SOUND_OBJ_WIGGLER_TALK,
    SOUND_GENERAL_YOSHI_TALK,
#if defined(VERSION_JP) || defined(VERSION_US)
    NO_SOUND,
    NO_SOUND,
    NO_SOUND,
    NO_SOUND,
#endif
};

u8 sNumProcessedSoundRequests = 0;
u8 sSoundRequestCount = 0;

// Each table contains a sequence ID, conditional channel-volume settings, and a fallback.
// List the conditions in MusicDynConditionTypes order to match the decoder's bit scan.

enum MusicDynConditionTypes {
    MARIO_X_GE,
    MARIO_Y_GE,
    MARIO_Z_GE,
    MARIO_X_LT,
    MARIO_Y_LT,
    MARIO_Z_LT,
    MARIO_IS_IN_AREA,
    MARIO_IS_IN_ROOM,
};

#define DYN1(cond1, val1, res) (s16)(1 << (15 - cond1) | res), val1
#define DYN2(cond1, val1, cond2, val2, res)                                                            \
    (s16)(1 << (15 - cond1) | 1 << (15 - cond2) | res), val1, val2
#define DYN3(cond1, val1, cond2, val2, cond3, val3, res)                                               \
    (s16)(1 << (15 - cond1) | 1 << (15 - cond2) | 1 << (15 - cond3) | res), val1, val2, val3

s16 sDynBbh[] = {
    SEQ_LEVEL_SPOOKY,
    DYN1(MARIO_IS_IN_ROOM, BBH_OUTSIDE_ROOM, 6),
    DYN1(MARIO_IS_IN_ROOM, BBH_NEAR_MERRY_GO_ROUND_ROOM, 6),
    5,
};
s16 sDynDdd[] = {
    SEQ_LEVEL_WATER,
    DYN2(MARIO_X_LT, -800, MARIO_IS_IN_AREA, AREA_DDD_WHIRLPOOL & 0xf, 0),
    DYN3(MARIO_Y_GE, -2000, MARIO_X_LT, 470, MARIO_IS_IN_AREA, AREA_DDD_WHIRLPOOL & 0xf, 0),
    DYN2(MARIO_Y_GE, 100, MARIO_IS_IN_AREA, AREA_DDD_SUB & 0xf, 2),
    1,
};
s16 sDynJrb[] = {
    SEQ_LEVEL_WATER,
    DYN2(MARIO_Y_GE, 945, MARIO_X_LT, -5260, 0),
    DYN1(MARIO_IS_IN_AREA, AREA_JRB_SHIP & 0xf, 0),
    DYN1(MARIO_Y_GE, 1000, 0),
    DYN2(MARIO_Y_GE, -3100, MARIO_Z_LT, -900, 2),
    1,
    5, // bogus entry, ignored (was JRB originally intended to have spooky music?)
};
s16 sDynWdw[] = {
    SEQ_LEVEL_UNDERGROUND,
    DYN2(MARIO_Y_LT, -670, MARIO_IS_IN_AREA, AREA_WDW_MAIN & 0xf, 4),
    DYN1(MARIO_IS_IN_AREA, AREA_WDW_TOWN & 0xf, 4),
    3,
};
s16 sDynHmc[] = {
    SEQ_LEVEL_UNDERGROUND,
    DYN2(MARIO_X_GE, 0, MARIO_Y_LT, -203, 4),
    DYN2(MARIO_X_LT, 0, MARIO_Y_LT, -2400, 4),
    3,
};
s16 sDynUnk38[] = {
    SEQ_LEVEL_UNDERGROUND,
    DYN1(MARIO_IS_IN_AREA, 1, 3),
    DYN1(MARIO_IS_IN_AREA, 2, 4),
    DYN1(MARIO_IS_IN_AREA, 3, 7),
    0,
};
s16 sDynNone[] = { SEQ_SOUND_PLAYER, 0 };

u8 sCurrentMusicDynamic = 0xff;
u8 sBackgroundMusicForDynamics = SEQUENCE_NONE;

#define STUB_LEVEL(_0, _1, _2, _3, _4, _5, _6, leveldyn, _8) leveldyn,
#define DEFINE_LEVEL(_0, _1, _2, _3, _4, _5, _6, _7, _8, leveldyn, _10) leveldyn,

#define _ sDynNone
s16 *sLevelDynamics[LEVEL_COUNT] = {
    _, // LEVEL_NONE
#include "levels/level_defines.h"
};
#undef _
#undef STUB_LEVEL
#undef DEFINE_LEVEL

struct MusicDynamic {
    /*0x0*/ s16 bits1;
    /*0x2*/ u16 volScale1;
    /*0x4*/ s16 dur1;
    /*0x6*/ s16 bits2;
    /*0x8*/ u16 volScale2;
    /*0xA*/ s16 dur2;
}; // size = 0xC

struct MusicDynamic sMusicDynamics[8] = {
    { 0x0000, 127, 100, 0x0e43, 0, 100 }, // SEQ_LEVEL_WATER
    { 0x0003, 127, 100, 0x0e40, 0, 100 }, // SEQ_LEVEL_WATER
    { 0x0e43, 127, 200, 0x0000, 0, 200 }, // SEQ_LEVEL_WATER
    { 0x02ff, 127, 100, 0x0100, 0, 100 }, // SEQ_LEVEL_UNDERGROUND
    { 0x03f7, 127, 100, 0x0008, 0, 100 }, // SEQ_LEVEL_UNDERGROUND
    { 0x0070, 127, 10, 0x0000, 0, 100 },  // SEQ_LEVEL_SPOOKY
    { 0x0000, 127, 100, 0x0070, 0, 10 },  // SEQ_LEVEL_SPOOKY
    { 0xffff, 127, 100, 0x0000, 0, 100 }, // any (unused)
};

#define STUB_LEVEL(_0, _1, _2, _3, echo1, echo2, echo3, _7, _8) { echo1, echo2, echo3 },
#define DEFINE_LEVEL(_0, _1, _2, _3, _4, _5, echo1, echo2, echo3, _9, _10) { echo1, echo2, echo3 },

s8 sLevelAreaReverbs[LEVEL_COUNT][3] = {
    { 0x00, 0x00, 0x00 }, // LEVEL_NONE
#include "levels/level_defines.h"
};
#undef STUB_LEVEL
#undef DEFINE_LEVEL

#define STUB_LEVEL(_0, _1, _2, volume, _4, _5, _6, _7, _8) volume,
#define DEFINE_LEVEL(_0, _1, _2, _3, _4, volume, _6, _7, _8, _9, _10) volume,

u16 sLevelAcousticReaches[LEVEL_COUNT] = {
    20000, // LEVEL_NONE
#include "levels/level_defines.h"
};

#undef STUB_LEVEL
#undef DEFINE_LEVEL

#define AUDIO_MAX_DISTANCE 22000.0f

#define LOW_VOLUME_REVERB 40.0f

#ifdef VERSION_JP
#define VOLUME_RANGE_UNK1 0.8f
#define VOLUME_RANGE_UNK2 1.0f
#else
#define VOLUME_RANGE_UNK1 0.9f
#define VOLUME_RANGE_UNK2 0.8f
#endif

u8 sCurrentBackgroundMusicSeqId = SEQUENCE_NONE;
u8 sMusicDynamicDelay = 0;
u8 sSoundBankUsedListBack[SOUND_BANK_COUNT] = { [0 ... SOUND_BANK_COUNT - 1] = 0 };
u8 sSoundBankFreeListFront[SOUND_BANK_COUNT] = { [0 ... SOUND_BANK_COUNT - 1] = 1 };
u8 sNumSoundsInBank[SOUND_BANK_COUNT] = { [0 ... SOUND_BANK_COUNT - 1] = 0 }; // only used for debugging
u8 sMaxChannelsForSoundBank[SOUND_BANK_COUNT] = { [0 ... SOUND_BANK_COUNT - 1] = 1 };

static s32 is_mario_voice_id(u8 soundId) {
    // Channel 2 interleaves Peach's letter with Mario's calls. Peach's ending starts at 0x38.
    return soundId < 0x38 && soundId != 0x28;
}

static u8 sLastJumpVoice = 0xFF;

// Match the channel 2 table in 00_sound_player.s. Treat Hoo and the dive's
// Hoo-hoo as one call, and collapse all four IDs that play Yahoo.
static u8 start_jump_voice(u8 id) {
    u8 call = id;
    if (id == 0x03 || id == 0x29 || id == 0x2A) {
        call = 0x02;
    } else if (id >= 0x2B && id <= 0x2D) {
        call = 0x04;
    } else if (id > 0x04 && id != 0x2E && id != 0x2F) {
        sLastJumpVoice = 0xFF;
        return id;
    }

    if (call == sLastJumpVoice) {
        if (call <= 0x02) {
            // Choose between the other two single-jump calls.
            id = (call + 1 + ((gAudioRandom >> 8) & 1)) % 3;
        } else if (call == 0x04) {
            id = 0x2E + ((gAudioRandom >> 8) & 1);
        } else {
            id = 0x04;
        }
        call = id;
    }
    sLastJumpVoice = call;
    return id;
}

f32 audio_options_channel_gain(struct SequenceChannel *channel) {
    if (channel->seqPlayer != &gSequencePlayers[SEQ_PLAYER_SFX]) {
        return game_options_music_gain();
    }
    s32 first = 0;
    for (s32 bank = 0; bank < SOUND_BANK_COUNT && first < CHANNELS_MAX; bank++) {
        for (s32 index = first; index < first + sMaxChannelsForSoundBank[bank] && index < CHANNELS_MAX;
             index++) {
            if (channel == gSequencePlayers[SEQ_PLAYER_SFX].channels[index]) {
                if (bank == SOUND_BANK_HEALTH) {
                    return game_options_health_warning_gain();
                }
                // The sound-player script retains the playing clip's ID in slot 4.
                if (bank == SOUND_BANK_VOICE && is_mario_voice_id((u8) channel->soundScriptIO[4])) {
                    return game_options_mario_voice_gain();
                }
                return game_options_effects_gain();
            }
        }
        first += sMaxChannelsForSoundBank[bank];
    }
    return game_options_effects_gain();
}

// sBackgroundMusicMaxTargetVolume and sBackgroundMusicTargetVolume use the 0x80
// bit to indicate that they are set, and the rest of the bits for the actual value
#define TARGET_VOLUME_IS_PRESENT_FLAG 0x80
#define TARGET_VOLUME_VALUE_MASK 0x7f
#define TARGET_VOLUME_UNSET 0x00

f32 gGlobalSoundSource[3] GP_DATA(gGlobalSoundSource) = { 0.0f, 0.0f, 0.0f };
u8 sSoundBankDisabled[16] = { 0 };
u8 sHasStartedFadeOut = FALSE;
u16 sSoundBanksThatLowerBackgroundMusic = 0;
u8 sBackgroundMusicMaxTargetVolume = TARGET_VOLUME_UNSET;
u8 D_80332120 = 0;
u8 D_80332124 = 0;

#if defined(VERSION_EU) || defined(VERSION_SH)
u8 D_EU_80300558 = 0;
#endif

u8 sBackgroundMusicQueueSize = 0;

// bss
#if defined(VERSION_JP) || defined(VERSION_US)
s16 *gCurrAiBuffer;
#endif
#ifdef VERSION_SH
struct UnkStruct80343D00 D_SH_80343D00;
#endif

struct Sound sSoundRequests[0x100];
struct ChannelVolumeScaleFade D_80360928[SEQUENCE_PLAYERS][CHANNELS_MAX];
u8 sUsedChannelsForSoundBank[SOUND_BANK_COUNT];
u8 sCurrentSound[SOUND_BANK_COUNT][MAX_CHANNELS_PER_SOUND_BANK]; // index into sSoundBanks

/**
 * For each sound bank, a pool containing the currently active sounds for that bank.
 * The free and used slots in these pools are linked lists. The element sSoundBanks[bank][0]
 * is used as a list header for the used list, and never holds an actual sound. See also
 * sSoundBankUsedListBack and sSoundBankFreeListFront.
 */
struct SoundCharacteristics sSoundBanks[SOUND_BANK_COUNT][40];

u8 sSoundMovingSpeed[SOUND_BANK_COUNT];
u8 sBackgroundMusicTargetVolume;
static u8 sBbhBackgroundMusicStopped;
static u8 sLowerBackgroundMusicVolume;
struct SequenceQueueItem sBackgroundMusicQueue[MAX_BACKGROUND_MUSIC_QUEUE_SIZE];

#if defined(VERSION_EU) || defined(VERSION_SH)
s32 unk_sh_8034754C;
#endif

#ifdef VERSION_EU
OSMesgQueue OSMesgQueue0;
OSMesgQueue OSMesgQueue1;
OSMesgQueue OSMesgQueue2;
OSMesgQueue OSMesgQueue3;
extern OSMesgQueue *OSMesgQueues[];

struct EuAudioCmd sAudioCmd[0x100];

OSMesg OSMesg0;
s32 pad1; // why is there 1 s32 here
OSMesg OSMesg1;
s32 pad2[2];    // it's not just that the struct is bigger than we think, because there are 2 here
OSMesg OSMesg2; // and none here. wth nintendo
OSMesg OSMesg3;
#else // VERSION_SH
extern OSMesgQueue *D_SH_80350F88;
extern OSMesgQueue *D_SH_80350FA8;
#endif

typedef s32 FadeT;

// some sort of main thread -> sound thread dispatchers
extern void func_802ad728(u32 bits, f32 arg);
extern void func_802ad74c(u32 bits, u32 arg);
extern void func_802ad770(u32 bits, s8 arg);

static void update_background_music_after_sound(u8 bank, u8 soundIndex);
static void update_game_sound(void);
static void fade_channel_volume_scale(u8 player, u8 channelId, u8 targetScale, u16 fadeTimer);
void process_level_music_dynamics(void);
static u8 begin_background_music_fade(u16 fadeDuration);
void func_80320ED8(void);

/**
 * Fade out a sequence player
 * Called from threads: thread5_game_loop
 */
#if defined(VERSION_EU) || defined(VERSION_SH)
void audio_reset_session_eu(s32 presetId) {
    OSMesg mesg;
#ifdef VERSION_SH
    osRecvMesg(D_SH_80350FA8, &mesg, OS_MESG_NOBLOCK);
    osSendMesg(D_SH_80350F88, (OSMesg) presetId, OS_MESG_NOBLOCK);
    osRecvMesg(D_SH_80350FA8, &mesg, OS_MESG_BLOCK);
    if ((s32) mesg != presetId) {
        osRecvMesg(D_SH_80350FA8, &mesg, OS_MESG_BLOCK);
    }

#else
    osRecvMesg(OSMesgQueues[3], &mesg, OS_MESG_NOBLOCK);
    osSendMesg(OSMesgQueues[2], (OSMesg) presetId, OS_MESG_NOBLOCK);
    osRecvMesg(OSMesgQueues[3], &mesg, OS_MESG_BLOCK);
    if ((s32) mesg != presetId) {
        osRecvMesg(OSMesgQueues[3], &mesg, OS_MESG_BLOCK);
    }
#endif
}
#endif

#if defined(VERSION_JP) || defined(VERSION_US)
/**
 * Called from threads: thread3_main, thread5_game_loop
 */
static void seq_player_fade_to_zero_volume(s32 player, FadeT fadeDuration) {
    struct SequencePlayer *seqPlayer = &gSequencePlayers[player];

    // fadeDuration is never 0 in practice
    if (fadeDuration == 0) {
        fadeDuration++;
    }

    seqPlayer->fadeVelocity = -(seqPlayer->fadeVolume / fadeDuration);
    seqPlayer->state = SEQUENCE_PLAYER_STATE_FADE_OUT;
    seqPlayer->fadeRemainingFrames = fadeDuration;
}

/**
 * Called from threads: thread4_sound, thread5_game_loop
 */
static void func_8031D690(s32 player, FadeT fadeInTime) {
    struct SequencePlayer *seqPlayer = &gSequencePlayers[player];

    if (fadeInTime == 0 || seqPlayer->state == SEQUENCE_PLAYER_STATE_FADE_OUT) {
        return;
    }

    seqPlayer->state = SEQUENCE_PLAYER_STATE_2;
    seqPlayer->fadeRemainingFrames = fadeInTime;
    seqPlayer->fadeVolume = 0.0f;
    seqPlayer->fadeVelocity = 0.0f;
}
#endif

/**
 * Called from threads: thread5_game_loop
 */
static void seq_player_fade_to_percentage_of_volume(s32 player, FadeT fadeDuration, u8 percentage) {
    struct SequencePlayer *seqPlayer = &gSequencePlayers[player];
    f32 targetVolume;

#if defined(VERSION_EU) || defined(VERSION_SH)
    if (seqPlayer->state == SEQUENCE_PLAYER_STATE_2) {
        return;
    }
#else
    if (seqPlayer->state == SEQUENCE_PLAYER_STATE_FADE_OUT) {
        return;
    }
#endif

    targetVolume = (FLOAT_CAST(percentage) / 100.0f) * seqPlayer->fadeVolume;
    seqPlayer->volume = seqPlayer->fadeVolume;

    seqPlayer->fadeRemainingFrames = 0;
    if (fadeDuration == 0) {
        seqPlayer->fadeVolume = targetVolume;
        return;
    }
    seqPlayer->fadeVelocity = (targetVolume - seqPlayer->fadeVolume) / fadeDuration;
#if defined(VERSION_EU) || defined(VERSION_SH)
    seqPlayer->state = SEQUENCE_PLAYER_STATE_0;
#else
    seqPlayer->state = SEQUENCE_PLAYER_STATE_4;
#endif

    seqPlayer->fadeRemainingFrames = fadeDuration;
}

/**
 * Called from threads: thread3_main, thread4_sound, thread5_game_loop
 */
static void seq_player_fade_to_normal_volume(s32 player, FadeT fadeDuration) {
    struct SequencePlayer *seqPlayer = &gSequencePlayers[player];

#if defined(VERSION_EU) || defined(VERSION_SH)
    if (seqPlayer->state == SEQUENCE_PLAYER_STATE_2) {
        return;
    }
#else
    if (seqPlayer->state == SEQUENCE_PLAYER_STATE_FADE_OUT) {
        return;
    }
#endif

    seqPlayer->fadeRemainingFrames = 0;
    if (fadeDuration == 0) {
        seqPlayer->fadeVolume = seqPlayer->volume;
        return;
    }
    seqPlayer->fadeVelocity = (seqPlayer->volume - seqPlayer->fadeVolume) / fadeDuration;
#if defined(VERSION_EU) || defined(VERSION_SH)
    seqPlayer->state = SEQUENCE_PLAYER_STATE_0;
#else
    seqPlayer->state = SEQUENCE_PLAYER_STATE_2;
#endif

    seqPlayer->fadeRemainingFrames = fadeDuration;
}

/**
 * Called from threads: thread3_main, thread4_sound, thread5_game_loop
 */
static void seq_player_fade_to_target_volume(s32 player, FadeT fadeDuration, u8 targetVolume) {
    struct SequencePlayer *seqPlayer = &gSequencePlayers[player];

#if defined(VERSION_JP) || defined(VERSION_US)
    if (seqPlayer->state == SEQUENCE_PLAYER_STATE_FADE_OUT) {
        return;
    }
#endif

    seqPlayer->fadeRemainingFrames = 0;
    if (fadeDuration == 0) {
        seqPlayer->fadeVolume = (FLOAT_CAST(targetVolume) / 127.0f);
        return;
    }

    seqPlayer->fadeVelocity =
        (((f32) (FLOAT_CAST(targetVolume) / 127.0f) - seqPlayer->fadeVolume) / (f32) fadeDuration);
#if defined(VERSION_EU) || defined(VERSION_SH)
    seqPlayer->state = 0;
#else
    seqPlayer->state = SEQUENCE_PLAYER_STATE_4;
#endif

    seqPlayer->fadeRemainingFrames = fadeDuration;
}

#if defined(VERSION_EU) || defined(VERSION_SH)
#ifdef VERSION_EU
extern void func_802ad7a0(void);
#else
extern void func_sh_802F64C8(void);
#endif

/**
 * Called from threads: thread5_game_loop
 */
void maybe_tick_game_sound(void) {
    if (sGameLoopTicked != 0) {
        update_game_sound();
        sGameLoopTicked = 0;
    }
#ifdef VERSION_EU
    func_802ad7a0();
#else
    func_sh_802F64C8(); // moved in SH
#endif
}

void func_eu_802e9bec(s32 player, s32 channel, s32 arg2) {
    // EU verson of unused_803209D8
    // chan->stopSomething2 = arg2?
    func_802ad770(0x08000000 | (player & 0xff) << 16 | (channel & 0xff) << 8, (s8) arg2);
}

#else

/* Covers CPU preparation, a retained dispatch retry and the running RSP task. */
static volatile u8 sAudioTaskInFlight[2];

#if AUDIO_MUPEN_SAMPLE_CLOCK
#define AUDIO_SAMPLE_BUDGET_UNITS (gPal50 ? 50u : 60u)
#define AUDIO_SAMPLE_BUDGET_ALIGNMENT 16
#define AUDIO_SAMPLE_BUDGET_MAX_GAP 4
#define AUDIO_SAMPLE_BUDGET_MAX_FRAMES 2

struct AudioSampleBudget {
    u32 lastFrame;
    u32 frequency;
    u32 units;
    u32 sampleNumerator; // Fractional stereo samples in units of 1 / refresh rate.
};

static struct AudioSampleBudget sAudioSampleBudget;
#endif

/* Called once per accepted preparation, after the task and buffer guards. */
static s32 audio_get_frame_sample_count(u32 samplesRemainingInAI) {
    s32 samples =
        (s16) (((gSamplesPerFrameTarget - samplesRemainingInAI + EXTRA_BUFFERED_AI_SAMPLES_TARGET)
                & ~0xf)
               + SAMPLES_TO_OVERPRODUCE);

#if AUDIO_MUPEN_SAMPLE_CLOCK
    s32 useSampleClock = (gEmulator & EMU_MUPEN) != 0;

    if (useSampleClock) {
        u32 frame = (u32) gAudioFrameCount;
        u32 frequency = (u32) gAiFrequency;
        u32 elapsed = frame - sAudioSampleBudget.lastFrame;
        u32 units = AUDIO_SAMPLE_BUDGET_UNITS;
        u32 alignedUnits = units * AUDIO_SAMPLE_BUDGET_ALIGNMENT;
        u32 maximumBudget =
            gSamplesPerFrameTarget * units * AUDIO_SAMPLE_BUDGET_MAX_FRAMES + alignedUnits - 1;

        // A new rate/counter epoch starts without adding playback latency.
        if (sAudioSampleBudget.units != units || sAudioSampleBudget.frequency != frequency
            || elapsed == 0 || elapsed > units) {
            sAudioSampleBudget.sampleNumerator = 0;
            elapsed = 1;
        }
        if (elapsed > AUDIO_SAMPLE_BUDGET_MAX_GAP) {
            elapsed = AUDIO_SAMPLE_BUDGET_MAX_GAP;
        }
        sAudioSampleBudget.units = units;
        sAudioSampleBudget.lastFrame = frame;
        sAudioSampleBudget.frequency = frequency;
        sAudioSampleBudget.sampleNumerator += elapsed * frequency;
        if (sAudioSampleBudget.sampleNumerator > maximumBudget) {
            sAudioSampleBudget.sampleNumerator = maximumBudget;
        }
        samples = sAudioSampleBudget.sampleNumerator / alignedUnits * AUDIO_SAMPLE_BUDGET_ALIGNMENT;
    }
#endif

    if (samples < gMinAiBufferLength) {
        samples = gMinAiBufferLength;
    }
    if (samples > gSamplesPerFrameTarget + SAMPLES_TO_OVERPRODUCE) {
        samples = gSamplesPerFrameTarget + SAMPLES_TO_OVERPRODUCE;
    }

#if AUDIO_MUPEN_SAMPLE_CLOCK
    if (useSampleClock) {
        // Spend only the clamped count actually assigned to the owned buffer.
        sAudioSampleBudget.sampleNumerator -= samples * sAudioSampleBudget.units;
    }
#endif
    return samples;
}

void audio_wait_for_frame_tasks(void) {
    // The caller holds the load lock; higher-priority threads finish old work.
    while (sAudioTaskInFlight[0] || sAudioTaskInFlight[1]) {
    }
    audio_wait_for_sample_dmas();
}

void audio_wait_for_bank_readers(void) {
    // Music changes in update_game_sound run inside the claimed slot, before
    // synthesis. Only the other slot can already contain commands reading a bank.
    if (osGetThreadId(NULL) == THREAD_4_SOUND) {
        while (sAudioTaskInFlight[gAudioTaskIndex ^ 1]) {
        }
    } else {
        audio_wait_for_frame_tasks();
    }
}

#if AUDIO_IMMEDIATE_TASKS
enum AudioBufferState {
    AUDIO_BUFFER_FREE,
    AUDIO_BUFFER_RENDERING,
    AUDIO_BUFFER_READY,
    AUDIO_BUFFER_QUEUED,
};

/* Only completion writes READY from the scheduler; the sound thread owns
 * allocation and the two-entry AI FIFO. Length alone does not imply readiness. */
static volatile u8 sAudioBufferStates[NUMAIBUFFERS];
static u8 sAudioAiQueue[2];
static u8 sAudioAiQueueCount;
static u8 sAudioSubmitIndex = 1;
static volatile u8 sAudioSubmissionLate;

static void audio_reclaim_played_buffers(void) {
    u32 status = IO_READ(AI_STATUS_REG);
    s32 queued;
    if (status & AI_STATUS_FIFO_FULL) {
        queued = 2;
    } else if (status & AI_STATUS_DMA_BUSY) {
        queued = 1;
    } else {
        queued = 0;
    }

    // Hardware can only consume entries between this snapshot and submission.
    while (sAudioAiQueueCount > queued) {
        sAudioBufferStates[sAudioAiQueue[0]] = AUDIO_BUFFER_FREE;
        sAudioAiQueue[0] = sAudioAiQueue[1];
        sAudioAiQueueCount--;
    }
}

static void audio_submit_frame_buffer(void) {
    s32 index = sAudioSubmitIndex;

    // Latch before rereading READY so a completion racing this check is serviced.
    sAudioSubmissionLate = sAudioBufferStates[index] == AUDIO_BUFFER_RENDERING;
    if (sAudioBufferStates[index] == AUDIO_BUFFER_READY && sAudioAiQueueCount < 2) {
        audio_options_output_prepare(index);
        if (osAiSetNextBuffer(gAiBuffers[index], gAiBufferLengths[index] * 4) == 0) {
            sAudioBufferStates[index] = AUDIO_BUFFER_QUEUED;
            sAudioAiQueue[sAudioAiQueueCount++] = index;
            sAudioSubmitIndex = (index + 1) % NUMAIBUFFERS;
            sAudioSubmissionLate = FALSE;
        }
    }
}

void audio_submit_late_frame_buffer(void) {
    // A task missing VBlank can still use the existing AI reserve before it drains.
    if (sAudioSubmissionLate) {
        audio_reclaim_played_buffers();
        audio_submit_frame_buffer();
    }
}

static s32 audio_frame_buffer_available(s32 index) {
    // One outstanding task also protects the double-buffered commands and DMAs.
    for (s32 i = 0; i < NUMAIBUFFERS; i++) {
        if (sAudioBufferStates[i] == AUDIO_BUFFER_RENDERING) {
            return FALSE;
        }
    }
    return sAudioBufferStates[index] == AUDIO_BUFFER_FREE;
}
#endif

void audio_init_frame_tasks(void) {
    audio_options_output_reset();
    // These globals lie outside the loader's audio BSS markers and survive soft reset.
    // Only boot may discard ownership; live sound_reset must finish its old tasks.
    for (u32 i = 0; i < ARRAY_COUNT(sAudioTaskInFlight); i++) {
        sAudioTaskInFlight[i] = FALSE;
    }
#if AUDIO_IMMEDIATE_TASKS
    for (u32 i = 0; i < ARRAY_COUNT(sAudioBufferStates); i++) {
        sAudioBufferStates[i] = AUDIO_BUFFER_FREE;
    }
    for (u32 i = 0; i < ARRAY_COUNT(sAudioAiQueue); i++) {
        sAudioAiQueue[i] = 0;
    }
    sAudioAiQueueCount = 0;
    sAudioSubmitIndex = 1;
    sAudioSubmissionLate = FALSE;
#endif
#if AUDIO_MUPEN_SAMPLE_CLOCK
    sAudioSampleBudget.lastFrame = 0;
    sAudioSampleBudget.frequency = 0;
    sAudioSampleBudget.sampleNumerator = 0;
#endif
}

s32 audio_complete_frame_task(struct SPTask *task) {
    s32 validTask = FALSE;
    for (u32 i = 0; i < ARRAY_COUNT(gAudioTasks); i++) {
        if (task == &gAudioTasks[i] && sAudioTaskInFlight[i]) {
            sAudioTaskInFlight[i] = FALSE;
            validTask = TRUE;
            break;
        }
    }
    if (!validTask) {
        return FALSE;
    }
#if AUDIO_IMMEDIATE_TASKS
    s32 index = (s32) task->msg - 1;

    if (index >= 0 && index < NUMAIBUFFERS && sAudioBufferStates[index] == AUDIO_BUFFER_RENDERING) {
        sAudioBufferStates[index] = AUDIO_BUFFER_READY;
        return sAudioSubmissionLate && index == sAudioSubmitIndex;
    }
#endif
    return FALSE;
}

/**
 * Called from threads: thread4_sound
 */
struct SPTask *create_next_audio_frame_task(void) {
    u32 samplesRemainingInAI;
    s32 writtenCmds;
    s32 index;
    OSTask_t *task;

    gAudioFrameCount++;
    if (gAudioLoadLock != AUDIO_LOCK_NOT_LOADING) {
        stubbed_printf("DAC:Lost 1 Frame.\n");
        return NULL;
    }
    if (sAudioTaskInFlight[gAudioTaskIndex ^ 1]) {
        return NULL;
    }

#if AUDIO_IMMEDIATE_TASKS
    audio_reclaim_played_buffers();
    samplesRemainingInAI = osAiGetLength() / 4;
    audio_submit_frame_buffer();
    index = (gCurrAiBufferIndex + 1) % NUMAIBUFFERS;
    if (!gAudioEnabled || !audio_frame_buffer_available(index)) {
        return NULL;
    }
    gCurrAiBufferIndex = index;
    sAudioBufferStates[index] = AUDIO_BUFFER_RENDERING;
#else
    if (!gAudioEnabled) {
        return NULL;
    }
    gCurrAiBufferIndex = (gCurrAiBufferIndex + 1) % NUMAIBUFFERS;
    index = (gCurrAiBufferIndex - 2 + NUMAIBUFFERS) % NUMAIBUFFERS;
    samplesRemainingInAI = osAiGetLength() / 4;
    if (gAiBufferLengths[index] != 0) {
        audio_options_output_prepare(index);
        osAiSetNextBuffer(gAiBuffers[index], gAiBufferLengths[index] * 4);
    }
#endif
    gAudioTaskIndex ^= 1;
    sAudioTaskInFlight[gAudioTaskIndex] = TRUE;
    audio_wait_for_sample_dmas();

    gAudioTask = &gAudioTasks[gAudioTaskIndex];
    gAudioCmd = gAudioCmdBuffers[gAudioTaskIndex];

    index = gCurrAiBufferIndex;
    audio_options_output_begin(index);
    gCurrAiBuffer = gAiBuffers[index];
    gAiBufferLengths[index] = audio_get_frame_sample_count(samplesRemainingInAI);

    if (sGameLoopTicked != 0) {
        update_game_sound();
        sGameLoopTicked = 0;
    }

    gAudioCmd = synthesis_execute(gAudioCmd, &writtenCmds, gCurrAiBuffer, gAiBufferLengths[index]);
    gAudioRandom = (gAudioRandom + gAudioFrameCount) * gAudioFrameCount;

    index = gAudioTaskIndex;
    gAudioTask->msgqueue = NULL;
#if AUDIO_IMMEDIATE_TASKS
    gAudioTask->msg = (OSMesg) (gCurrAiBufferIndex + 1);
#else
    gAudioTask->msg = NULL;
#endif

    task = &gAudioTask->task.t;
    task->type = M_AUDTASK;
    task->flags = 0;
    task->ucode_boot = rspbootTextStart;
    task->ucode_boot_size = (u8 *) rspbootTextEnd - (u8 *) rspbootTextStart;
    task->ucode = aspMainTextStart;
    task->ucode_size = 0x800; // (this size is ignored)
    task->ucode_data = aspMainDataStart;
    task->ucode_data_size = (aspMainDataEnd - aspMainDataStart) * sizeof(u64);
    task->dram_stack = NULL;
    task->dram_stack_size = 0;
    task->output_buff = NULL;
    task->output_buff_size = NULL;
    task->data_ptr = gAudioCmdBuffers[index];
    task->data_size = writtenCmds * sizeof(u64);
    task->yield_data_ptr = NULL;
    task->yield_data_size = 0;

    assertf(writtenCmds <= gMaxAudioCmds, "Audio RSP pool exceeded: %d command(s) over!",
            writtenCmds - gMaxAudioCmds);

#if AUDIO_IMMEDIATE_TASKS
    // Starting this frame removes the implicit one-frame sample-DMA wait.
    if (gCurrAudioFrameDmaCount != 0) {
#ifdef USE_PROFILER
        u32 waitStart = profiler_audio_wait_started();
#endif
        audio_wait_for_sample_dmas();
#ifdef USE_PROFILER
        profiler_audio_waited(osGetCount() - waitStart);
#endif
    }
#endif
    decrease_sample_dma_ttls();

    return gAudioTask;
}
#endif

/**
 * Called from threads: thread5_game_loop
 */
void play_sound(s32 soundBits, f32 *pos) {
    play_sound_with_rumble(soundBits, pos, 0, 0);
}

void play_sound_with_rumble(s32 soundBits, f32 *pos, s16 time, s16 level) {
    // Match samples regardless of priority; OOOF and OOOF2 share a pain voice.
    switch ((u32) soundBits & (SOUNDARGS_MASK_BANK | SOUNDARGS_MASK_SOUNDID)) {
        case (SOUND_MARIO_ATTACKED & (SOUNDARGS_MASK_BANK | SOUNDARGS_MASK_SOUNDID)):
        case (SOUND_MARIO_OOOF & (SOUNDARGS_MASK_BANK | SOUNDARGS_MASK_SOUNDID)):
        case (SOUND_MARIO_ON_FIRE & (SOUNDARGS_MASK_BANK | SOUNDARGS_MASK_SOUNDID)):
        case (SOUND_MARIO_DOH & (SOUNDARGS_MASK_BANK | SOUNDARGS_MASK_SOUNDID)):
            if (game_options_damage_voice_muted()) {
                return;
            }
            break;
        default:
            break;
    }
    assertf(((soundBits & SOUNDARGS_MASK_SOUNDID) >> SOUNDARGS_SHIFT_SOUNDID) != 0xff,
            "Sfx tables do not support a sound id of 0xff!");
    u8 nextRequest = sSoundRequestCount + 1;
    // Reserve one slot so a full queue cannot wrap around and look empty.
    if (nextRequest == sNumProcessedSoundRequests) {
        return;
    }
    sSoundRequests[sSoundRequestCount].soundBits = soundBits;
    sSoundRequests[sSoundRequestCount].position = pos;
    sSoundRequests[sSoundRequestCount].rumbleTime = time;
    sSoundRequests[sSoundRequestCount].rumbleLevel = level;
    sSoundRequestCount = nextRequest;
}

/**
 * Called from threads: thread4_sound, thread5_game_loop (EU only)
 */
static void process_sound_request(u32 bits, f32 *pos, s16 rumbleTime, s16 rumbleLevel) {
    s32 counter = 0;

    s32 bank = (bits & SOUNDARGS_MASK_BANK) >> SOUNDARGS_SHIFT_BANK;

    if (sSoundBankDisabled[bank]) {
        return;
    }

    s32 soundIndex = sSoundBanks[bank][0].next;
    while (soundIndex != 0xff && soundIndex != 0) {
        // If an existing sound from the same source exists in the bank, then we should either
        // interrupt that sound and replace it with the new sound, or we should drop the new sound.
        if (sSoundBanks[bank][soundIndex].x == pos) {
            // If the existing sound has lower or equal priority, then we should replace it.
            // Otherwise the new sound will be dropped.
            if ((sSoundBanks[bank][soundIndex].soundBits & SOUNDARGS_MASK_PRIORITY)
                <= (bits & SOUNDARGS_MASK_PRIORITY)) {

                // If the existing sound is discrete or is a different continuous sound, then
                // interrupt it and play the new sound instead.
                // Otherwise the new sound is continuous and equals the existing sound, so we just
                // need to update the sound's freshness.
                if ((sSoundBanks[bank][soundIndex].soundBits & SOUND_DISCRETE) != 0
                    || (bits & SOUNDARGS_MASK_SOUNDID)
                           != (sSoundBanks[bank][soundIndex].soundBits & SOUNDARGS_MASK_SOUNDID)) {
                    update_background_music_after_sound(bank, soundIndex);
                    sSoundBanks[bank][soundIndex].soundBits = bits;
                    sSoundBanks[bank][soundIndex].rumbleTime = rumbleTime;
                    sSoundBanks[bank][soundIndex].rumbleLevel = rumbleLevel;
                    // In practice, the starting status is always WAITING
                    sSoundBanks[bank][soundIndex].soundStatus = bits & SOUNDARGS_MASK_STATUS;
                }

                // Reset freshness:
                // - For discrete sounds, this gives the sound SOUND_MAX_FRESHNESS frames to play
                //   before it gets deleted for being stale
                // - For continuous sounds, this gives it another 2 frames before play_sound must
                //   be called again to keep it playing
                sSoundBanks[bank][soundIndex].freshness = SOUND_MAX_FRESHNESS;
            }

            // Prevent allocating a new node - if the existing sound had higher piority, then the
            // new sound will be dropped
            soundIndex = 0;
        } else {
            soundIndex = sSoundBanks[bank][soundIndex].next;
        }
        counter++;
    }

    if (counter == 0) {
        sSoundMovingSpeed[bank] = 32;
    }

    // If free list has more than one element remaining
    if (sSoundBanks[bank][sSoundBankFreeListFront[bank]].next != 0xff && soundIndex != 0) {
        // Allocate from free list
        soundIndex = sSoundBankFreeListFront[bank];

        f32 dist = sqrtf(sqr(pos[0]) + sqr(pos[1]) + sqr(pos[2]));
        sSoundBanks[bank][soundIndex].x = &pos[0];
        sSoundBanks[bank][soundIndex].y = &pos[1];
        sSoundBanks[bank][soundIndex].z = &pos[2];
        sSoundBanks[bank][soundIndex].distance = dist;
        sSoundBanks[bank][soundIndex].soundBits = bits;
        sSoundBanks[bank][soundIndex].rumbleTime = rumbleTime;
        sSoundBanks[bank][soundIndex].rumbleLevel = rumbleLevel;
        // In practice, the starting status is always WAITING
        sSoundBanks[bank][soundIndex].soundStatus = bits & SOUNDARGS_MASK_STATUS;
        sSoundBanks[bank][soundIndex].freshness = SOUND_MAX_FRESHNESS;

        // Append to end of used list and pop from front of free list
        sSoundBanks[bank][soundIndex].prev = sSoundBankUsedListBack[bank];
        sSoundBanks[bank][sSoundBankUsedListBack[bank]].next = sSoundBankFreeListFront[bank];
        sSoundBankUsedListBack[bank] = sSoundBankFreeListFront[bank];
        sSoundBankFreeListFront[bank] = sSoundBanks[bank][sSoundBankFreeListFront[bank]].next;
        sSoundBanks[bank][sSoundBankFreeListFront[bank]].prev = 0xff;
        sSoundBanks[bank][soundIndex].next = 0xff;
    }
}

/**
 * Processes all sound requests
 *
 * Called from threads: thread4_sound, thread5_game_loop (EU only)
 */
static void process_all_sound_requests(void) {
    struct Sound *sound;

    while (sSoundRequestCount != sNumProcessedSoundRequests) {
        sound = &sSoundRequests[sNumProcessedSoundRequests];
        if (sound->soundBits != NO_SOUND) {
            process_sound_request(sound->soundBits, sound->position, sound->rumbleTime,
                                  sound->rumbleLevel);
        }
        sNumProcessedSoundRequests++;
    }
}

/**
 * Called from threads: thread4_sound, thread5_game_loop (EU only)
 */
static void delete_sound_from_bank(u8 bank, u8 soundIndex) {
    if (sSoundBankUsedListBack[bank] == soundIndex) {
        // Remove from end of used list
        sSoundBankUsedListBack[bank] = sSoundBanks[bank][soundIndex].prev;
    } else {
        // Set sound.next.prev to sound.prev
        sSoundBanks[bank][sSoundBanks[bank][soundIndex].next].prev = sSoundBanks[bank][soundIndex].prev;
    }

    // Set sound.prev.next to sound.next
    sSoundBanks[bank][sSoundBanks[bank][soundIndex].prev].next = sSoundBanks[bank][soundIndex].next;

    // Push to front of free list
    sSoundBanks[bank][soundIndex].next = sSoundBankFreeListFront[bank];
    sSoundBanks[bank][soundIndex].prev = 0xff;
    sSoundBanks[bank][sSoundBankFreeListFront[bank]].prev = soundIndex;
    sSoundBankFreeListFront[bank] = soundIndex;
}

/**
 * Called from threads: thread3_main, thread4_sound, thread5_game_loop
 */
static void update_background_music_after_sound(u8 bank, u8 soundIndex) {
    if (sSoundBanks[bank][soundIndex].soundBits & SOUND_LOWER_BACKGROUND_MUSIC) {
        sSoundBanksThatLowerBackgroundMusic &= (1 << bank) ^ 0xffff;
        begin_background_music_fade(50);
    }
}

/**
 * Called from threads: thread4_sound, thread5_game_loop (EU only)
 */
static void select_current_sounds(u8 bank) {
    u32 isDiscreteAndStatus;
    u8 latestSoundIndex;
    u8 i;
    u8 j;
    u8 soundIndex;
    u32 liveSoundPriorities[16] = { 0x10000000, 0x10000000, 0x10000000, 0x10000000,
                                    0x10000000, 0x10000000, 0x10000000, 0x10000000,
                                    0x10000000, 0x10000000, 0x10000000, 0x10000000,
                                    0x10000000, 0x10000000, 0x10000000, 0x10000000 };
    u8 liveSoundIndices[16] = { 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
                                0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff };
    u8 liveSoundStatuses[16] = { 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
                                 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff };
    u8 numSoundsInBank = 0;
    u8 requestedPriority;

    //
    // Delete stale sounds and prioritize remaining sounds into the liveSound arrays
    //
    soundIndex = sSoundBanks[bank][0].next;
    while (soundIndex != 0xff) {
        latestSoundIndex = soundIndex;

        // If a discrete sound goes 10 frames without being played (because it is too low
        // priority), then mark it for deletion
        if ((sSoundBanks[bank][soundIndex].soundBits & (SOUND_DISCRETE | SOUNDARGS_MASK_STATUS))
            == (SOUND_DISCRETE | SOUND_STATUS_WAITING)) {
            if (sSoundBanks[bank][soundIndex].freshness-- == 0) {
                sSoundBanks[bank][soundIndex].soundBits = NO_SOUND;
            }
        }
        // If a continuous sound goes 2 frames without play_sound being called, then mark it for
        // deletion
        else if ((sSoundBanks[bank][soundIndex].soundBits & SOUND_DISCRETE) == 0) {
            if (sSoundBanks[bank][soundIndex].freshness-- == SOUND_MAX_FRESHNESS - 2) {
                update_background_music_after_sound(bank, soundIndex);
                sSoundBanks[bank][soundIndex].soundBits = NO_SOUND;
            }
        }

        // If a sound was marked for deletion and hasn't started playing yet, delete it now
        if (sSoundBanks[bank][soundIndex].soundBits == NO_SOUND
            && sSoundBanks[bank][soundIndex].soundStatus == SOUND_STATUS_WAITING) {
            // Since the current sound will be deleted, the next iteration should process
            // sound.prev.next
            latestSoundIndex = sSoundBanks[bank][soundIndex].prev;
            sSoundBanks[bank][soundIndex].soundStatus = SOUND_STATUS_STOPPED;
            delete_sound_from_bank(bank, soundIndex);
        }

        // If the current sound was not just deleted, consider it as a candidate for the currently
        // playing sound
        if (sSoundBanks[bank][soundIndex].soundStatus != SOUND_STATUS_STOPPED
            && soundIndex == latestSoundIndex) {

            // Recompute distance each frame since the sound's position may have changed
            sSoundBanks[bank][soundIndex].distance =
                sqrtf(sqr(*sSoundBanks[bank][soundIndex].x) + sqr(*sSoundBanks[bank][soundIndex].y)
                      + sqr(*sSoundBanks[bank][soundIndex].z));

            requestedPriority = (sSoundBanks[bank][soundIndex].soundBits & SOUNDARGS_MASK_PRIORITY)
                                >> SOUNDARGS_SHIFT_PRIORITY;

            // Recompute priority, possibly based on the sound's source position relative to the camera.
            // (Note that the sound's priority is the opposite of requestedPriority; lower is more
            // important)
            if (sSoundBanks[bank][soundIndex].soundBits & SOUND_NO_PRIORITY_LOSS) {
                sSoundBanks[bank][soundIndex].priority = 0x4c * (0xff - requestedPriority);
            } else if (*sSoundBanks[bank][soundIndex].z > 0.0f) {
                sSoundBanks[bank][soundIndex].priority =
                    (u32) sSoundBanks[bank][soundIndex].distance
                    + (u32) (*sSoundBanks[bank][soundIndex].z / 6.0f)
                    + 0x4c * (0xff - requestedPriority);
            } else {
                sSoundBanks[bank][soundIndex].priority =
                    (u32) sSoundBanks[bank][soundIndex].distance + 0x4c * (0xff - requestedPriority);
            }

            // Insert the sound into the liveSound arrays, keeping the arrays sorted by priority.
            // If more than sMaxChannelsForSoundBank[bank] sounds are live, then the
            // sound with lowest priority will be removed from the arrays.
            // In practice sMaxChannelsForSoundBank is always 1, so this code is overly general.
            for (i = 0; i < sMaxChannelsForSoundBank[bank]; i++) {
                // If the correct position is found
                if (liveSoundPriorities[i] >= sSoundBanks[bank][soundIndex].priority) {
                    // Shift remaining sounds to the right
                    for (j = sMaxChannelsForSoundBank[bank] - 1; j > i; j--) {
                        liveSoundPriorities[j] = liveSoundPriorities[j - 1];
                        liveSoundIndices[j] = liveSoundIndices[j - 1];
                        liveSoundStatuses[j] = liveSoundStatuses[j - 1];
                    }
                    // Insert the sound at index i
                    liveSoundPriorities[i] = sSoundBanks[bank][soundIndex].priority;
                    liveSoundIndices[i] = soundIndex;
                    liveSoundStatuses[i] = sSoundBanks[bank][soundIndex].soundStatus; // unused
                    // Break
                    i = sMaxChannelsForSoundBank[bank];
                }
            }

            numSoundsInBank++;
        }

        soundIndex = sSoundBanks[bank][latestSoundIndex].next;
    }

    sNumSoundsInBank[bank] = numSoundsInBank;
    sUsedChannelsForSoundBank[bank] = sMaxChannelsForSoundBank[bank];

    //
    // Remove any sounds from liveSoundIndices that are already playing.
    // Stop any currently playing sounds that are not in liveSoundIndices.
    //
    for (i = 0; i < sUsedChannelsForSoundBank[bank]; i++) {
        // Check if sCurrentSound[bank][i] is present in the liveSound arrays.
        for (soundIndex = 0; soundIndex < sUsedChannelsForSoundBank[bank]; soundIndex++) {
            if (liveSoundIndices[soundIndex] != 0xff
                && sCurrentSound[bank][i] == liveSoundIndices[soundIndex]) {
                // If found, remove it from liveSoundIndices
                liveSoundIndices[soundIndex] = 0xff;
                soundIndex = 0xfe; // Break. Afterward soundIndex will be 0xff
            }
        }

        // If it is not present in the liveSound arrays, then stop playing it
        if (soundIndex != 0xff) {
            if (sCurrentSound[bank][i] != 0xff) {
                // If the sound was marked for deletion and is playing, delete it
                if (sSoundBanks[bank][sCurrentSound[bank][i]].soundBits == NO_SOUND) {
                    if (sSoundBanks[bank][sCurrentSound[bank][i]].soundStatus == SOUND_STATUS_PLAYING) {
                        sSoundBanks[bank][sCurrentSound[bank][i]].soundStatus = SOUND_STATUS_STOPPED;
                        delete_sound_from_bank(bank, sCurrentSound[bank][i]);
                    }
                }

                // If the sound is discrete and is playing, then delete it
                isDiscreteAndStatus = sSoundBanks[bank][sCurrentSound[bank][i]].soundBits
                                      & (SOUND_DISCRETE | SOUNDARGS_MASK_STATUS);
                if (isDiscreteAndStatus >= (SOUND_DISCRETE | SOUND_STATUS_PLAYING)
                    && sSoundBanks[bank][sCurrentSound[bank][i]].soundStatus != SOUND_STATUS_STOPPED) {
                    update_background_music_after_sound(bank, sCurrentSound[bank][i]);

                    sSoundBanks[bank][sCurrentSound[bank][i]].soundBits = NO_SOUND;
                    sSoundBanks[bank][sCurrentSound[bank][i]].soundStatus = SOUND_STATUS_STOPPED;
                    delete_sound_from_bank(bank, sCurrentSound[bank][i]);
                }
                // If the sound is continuous and is playing, then stop playing it but don't delete
                // it. (A continuous sound shouldn't be deleted until it stops being requested)
                else {
                    if (isDiscreteAndStatus == SOUND_STATUS_PLAYING
                        && sSoundBanks[bank][sCurrentSound[bank][i]].soundStatus
                               != SOUND_STATUS_STOPPED) {
                        sSoundBanks[bank][sCurrentSound[bank][i]].soundStatus = SOUND_STATUS_WAITING;
                    }
                }
            }
            sCurrentSound[bank][i] = 0xff;
        }
    }

    //
    // Start playing the remaining sounds from liveSoundIndices.
    //
    for (soundIndex = 0; soundIndex < sUsedChannelsForSoundBank[bank]; soundIndex++) {
        if (liveSoundIndices[soundIndex] != 0xff) {
            for (i = 0; i < sUsedChannelsForSoundBank[bank]; i++) {
                if (sCurrentSound[bank][i] == 0xff) {
                    sCurrentSound[bank][i] = liveSoundIndices[soundIndex];

                    // Set (soundBits & status) to WAITING (soundStatus will be updated
                    // shortly after in update_game_sound)
                    sSoundBanks[bank][liveSoundIndices[soundIndex]].soundBits =
                        (sSoundBanks[bank][liveSoundIndices[soundIndex]].soundBits
                         & ~SOUNDARGS_MASK_STATUS)
                        + SOUND_STATUS_WAITING;

                    liveSoundIndices[i] = 0xff; // doesn't do anything
                    i = 0xfe;                   // break
                }
            }
        }
    }
}

/**
 * Given x and z coordinates, return the pan. This is a value nominally between
 * 0 and 1 that represents the audio direction.
 *
 * Pan:
 * 0.0 - fully left
 * 0.5 - center pan
 * 1.0 - fully right
 *
 * Called from threads: thread4_sound, thread5_game_loop (EU only)
 */
static f32 get_sound_pan(f32 x, f32 z) {
    f32 pan;

    f32 absX = absf(x);
    if (absX > AUDIO_MAX_DISTANCE) {
        absX = AUDIO_MAX_DISTANCE;
    }

    f32 absZ = absf(z);
    if (absZ > AUDIO_MAX_DISTANCE) {
        absZ = AUDIO_MAX_DISTANCE;
    }

    // There are 4 panning equations (12-hr clock used for angles)
    // 1. (0,0) fully-centered pan
    // 2. far right pan: between 1:30 and 4:30
    // 3. far left pan: between 7:30 and 10:30
    // 4. center pan: between 4:30 and 7:30 or between 10:30 and 1:30
    if (x == 0.0f && z == 0.0f) {
        // x and z being 0 results in a center pan
        pan = 0.5f;
    } else if (x >= 0.0f && absX >= absZ) {
        // far right pan
        pan = (1.0f - (2 * AUDIO_MAX_DISTANCE - absX) / (3.0f * (2 * AUDIO_MAX_DISTANCE - absZ)));
    } else if (x < 0 && absX > absZ) {
        // far left pan
        pan = (2 * AUDIO_MAX_DISTANCE - absX) / (3.0f * (2 * AUDIO_MAX_DISTANCE - absZ));
    } else {
        // center pan
        pan = 0.5f + x / (6.0f * absZ);
    }

    return pan;
}

/**
 * Called from threads: thread4_sound, thread5_game_loop (EU only)
 */
// A negative result identifies other sounds. Running thumps deepen smoothly
// from speed 24 to 48, with a bounded mix even during faster custom movement.
static f32 get_new_brother_step_weight(u8 bank, u8 soundIndex) {
    struct SoundCharacteristics *sound = &sSoundBanks[bank][soundIndex];
    u8 soundId = (sound->soundBits & SOUNDARGS_MASK_SOUNDID) >> SOUNDARGS_SHIFT_SOUNDID;
    if (bank != SOUND_BANK_DETAILS || soundId != 0x87
        || mario_character_palette() != MARIO_PALETTE_NEW_BROTHER || gMarioObject == NULL
        || sound->x != gMarioObject->header.gfx.cameraToObject) {
        return -1.0f;
    }
    f32 weight = (absf(gMarioStates[0].forwardVel) - 24.0f) / 24.0f;
    if (weight < 0.0f) {
        return 0.0f;
    }
    if (weight > 1.0f) {
        return 1.0f;
    }
    return weight;
}

static f32 get_mario_movement_volume_scale(u8 bank, u8 soundIndex) {
    struct SoundCharacteristics *sound = &sSoundBanks[bank][soundIndex];
    u8 soundId = (sound->soundBits & SOUNDARGS_MASK_SOUNDID) >> SOUNDARGS_SHIFT_SOUNDID;
    f32 stepWeight = get_new_brother_step_weight(bank, soundIndex);

    if (stepWeight >= 0.0f) {
        return 0.25f + 0.50f * stepWeight;
    }

    if (mario_character_palette() != MARIO_PALETTE_STANDARD || gMarioObject == NULL
        || sound->x != gMarioObject->header.gfx.cameraToObject) {
        return 1.0f;
    }

    if (bank == SOUND_BANK_DETAILS && soundId == 0x84) {
        return MARIO_JUMP_LANDING_VOLUME_SCALE;
    }
    if (bank != SOUND_BANK_ACTION) {
        return 1.0f;
    }
    // Terrain takeoffs/landings, heavy landings, Metal and underwater Metal variants.
    if (soundId <= 0x0f || (soundId >= 0x60 && soundId <= 0x67) || soundId == 0x28 || soundId == 0x29
        || soundId == 0x2b || soundId == 0x50 || soundId == 0x51) {
        return MARIO_JUMP_LANDING_VOLUME_SCALE;
    }
    // Terrain steps 0x10-0x17 and tiptoes 0x20-0x27; Metal, quicksand and underwater Metal steps.
    if ((soundId >= 0x10 && soundId <= 0x17) || (soundId >= 0x20 && soundId <= 0x27) || soundId == 0x2a
        || soundId == 0x2e || soundId == 0x2f || soundId == 0x52) {
        return MARIO_FOOTSTEP_VOLUME_SCALE;
    }
    return 1.0f;
}

/**
 * Called from threads: thread4_sound, thread5_game_loop (EU only)
 */
static f32 get_sound_volume(u8 bank, u8 soundIndex, f32 volumeRange) {
    f32 intensity;

    if (!(sSoundBanks[bank][soundIndex].soundBits & SOUND_NO_VOLUME_LOSS)) {
#ifdef VERSION_JP
        // Intensity linearly lowers from 1 at the camera to 0 at maxSoundDistance
        f32 maxSoundDistance = sLevelAcousticReaches[gCurrLevelNum];
        if (maxSoundDistance < sSoundBanks[bank][soundIndex].distance) {
            intensity = 0.0f;
        } else {
            intensity = 1.0 - (sSoundBanks[bank][soundIndex].distance / maxSoundDistance);
        }
#else
        s32 div = (bank < 3) ? 2 : 3;
        // Intensity linearly lowers from 1 at the camera to 1 - volumeRange at maxSoundDistance,
        // then it goes from 1 - volumeRange at maxSoundDistance to 0 at AUDIO_MAX_DISTANCE
        if (sSoundBanks[bank][soundIndex].distance > AUDIO_MAX_DISTANCE) {
            intensity = 0.0f;
        } else {
            f32 maxSoundDistance = sLevelAcousticReaches[gCurrLevelNum] / div;
            if (maxSoundDistance < sSoundBanks[bank][soundIndex].distance) {
                intensity = ((AUDIO_MAX_DISTANCE - sSoundBanks[bank][soundIndex].distance)
                             / (AUDIO_MAX_DISTANCE - maxSoundDistance))
                            * (1.0f - volumeRange);
            } else {
                intensity =
                    1.0f - sSoundBanks[bank][soundIndex].distance / maxSoundDistance * volumeRange;
            }
        }
#endif

        if (sSoundBanks[bank][soundIndex].soundBits & SOUND_VIBRATO) {
            if (intensity >= 0.08f) {
                intensity -= (f32) (gAudioRandom & 0xF) / 192.0f;
            }
        }
    } else {
        intensity = 1.0f;
    }

    // Rise quadratically from 1 - volumeRange to 1
    return (volumeRange * sqr(intensity) + 1.0f - volumeRange)
           * get_mario_movement_volume_scale(bank, soundIndex);
}

/**
 * Called from threads: thread4_sound, thread5_game_loop (EU only)
 */
static f32 get_sound_freq_scale(u8 bank, u8 item) {
    f32 amount;
    f32 voiceScale = 1.0f;
    f32 stepPitch = 1.0f;
    f32 stepWeight = get_new_brother_step_weight(bank, item);
    u8 soundId =
        (sSoundBanks[bank][item].soundBits & SOUNDARGS_MASK_SOUNDID) >> SOUNDARGS_SHIFT_SOUNDID;

    if (!(sSoundBanks[bank][item].soundBits & SOUND_CONSTANT_FREQUENCY)) {
        amount = sSoundBanks[bank][item].distance / AUDIO_MAX_DISTANCE;
        if (sSoundBanks[bank][item].soundBits & SOUND_VIBRATO) {
            amount += (f32) (gAudioRandom & 0xff) / 64.0f;
        }
    } else {
        amount = 0.0f;
    }

    if (bank == SOUND_BANK_VOICE && is_mario_voice_id(soundId)
        && mario_character_palette() == MARIO_PALETTE_NEW_BROTHER) {
        voiceScale = NEW_BROTHER_VOICE_PITCH_SCALE;
    }

    if (stepWeight >= 0.0f) {
        stepPitch = 1.35f - 0.25f * stepWeight;
    }

    // Goes from 1 at the camera to 1 + 1/15 at AUDIO_MAX_DISTANCE (and continues rising
    // farther than that)
    return (amount / 15.0f + 1.0f) * gConfig.audioFrequency * voiceScale * stepPitch;
}

/**
 * Called from threads: thread4_sound, thread5_game_loop (EU only)
 */
static u32 get_sound_reverb(UNUSED u8 bank, UNUSED u8 soundIndex, u8 channelIndex) {
    u8 area;
    u8 level;
    s8 areaEcho;
    s16 reverb;

    // Disable level reverb if NO_ECHO is set
    if (sSoundBanks[bank][soundIndex].soundBits & SOUND_NO_ECHO) {
        level = 0;
        area = 0;
    } else {
        level = (gCurrLevelNum > LEVEL_MAX ? LEVEL_MAX : gCurrLevelNum);
        area = gCurrAreaIndex - 1;
        if (area > 2) {
            area = 2;
        }
    }

    areaEcho = sLevelAreaReverbs[level][area];

    if (gAreaData[gCurrAreaIndex].useEchoOverride
        && !(sSoundBanks[bank][soundIndex].soundBits & SOUND_NO_ECHO)) {
        areaEcho = gAreaData[gCurrAreaIndex].echoOverride;
    }

    // reverb = reverb adjustment + level reverb (or level script override value) + a volume-dependent
    // value The volume-dependent value is 0 when volume is at maximum, and raises to LOW_VOLUME_REVERB
    // when the volume is 0
    reverb = (s16) ((u8) gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->soundScriptIO[5])
             + areaEcho;

    // NOTE: In some cases, it may be better to apply this after ensuring reverb is non-negative so the
    // result doesn't end up sounding way too dry. This has been left as-is however because in most
    // cases where negative reverb is even used, this is probably desirable anyway.
    reverb += (s16) ((1.0f - gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->volume)
                     * LOW_VOLUME_REVERB);

    if (reverb < 0 || areaEcho <= -0x80) {
        reverb = 0;
    } else if (reverb > 0x7f) {
        reverb = 0x7f;
    }
    return (u8) reverb;
}

/**
 * Called from the game loop thread to inform the audio thread that a new game
 * frame has started.
 *
 * Called from threads: thread5_game_loop
 */
void audio_signal_game_loop_tick(void) {
    sGameLoopTicked = 1;
#if defined(VERSION_EU) || defined(VERSION_SH)
    maybe_tick_game_sound();
#endif
}

#if SFX_BUDGET_TRIAL
// Unknown effects stay protected; only audited low-impact sources compete.
static s32 sound_budget_can_drop(struct SoundCharacteristics *sound) {
    if (sound->x == gGlobalSoundSource) {
        return FALSE;
    }
    if (gCurrLevelNum == LEVEL_CASTLE_GROUNDS
        && ((u32) sound->soundBits & ~SOUNDARGS_MASK_STATUS)
               == (SOUND_ENV_WATERFALL2 & ~SOUNDARGS_MASK_STATUS)) {
        return FALSE;
    }
    switch ((u32) sound->soundBits & ~SOUNDARGS_MASK_STATUS) {
        case SOUND_ENV_ELEVATOR1 & ~SOUNDARGS_MASK_STATUS:
        case SOUND_ENV_ELEVATOR2 & ~SOUNDARGS_MASK_STATUS:
        case SOUND_ENV_ELEVATOR3 & ~SOUNDARGS_MASK_STATUS:
        case SOUND_ENV_ELEVATOR4 & ~SOUNDARGS_MASK_STATUS:
        case SOUND_ENV_WATERFALL1 & ~SOUNDARGS_MASK_STATUS:
        case SOUND_ENV_WATERFALL2 & ~SOUNDARGS_MASK_STATUS:
        case SOUND_ENV_MOVINGSAND & ~SOUNDARGS_MASK_STATUS:
        case SOUND_ENV_DRONING1 & ~SOUNDARGS_MASK_STATUS:
        case SOUND_ENV_DRONING2 & ~SOUNDARGS_MASK_STATUS:
        case SOUND_ENV_MERRY_GO_ROUND_CREAKING & ~SOUNDARGS_MASK_STATUS:
        case SOUND_AIR_AMP_BUZZ & ~SOUNDARGS_MASK_STATUS:
        case SOUND_AIR_BLOW_FIRE & ~SOUNDARGS_MASK_STATUS:
        case SOUND_ENV_WIND1 & ~SOUNDARGS_MASK_STATUS:
        case SOUND_OBJ_GOOMBA_WALK & ~SOUNDARGS_MASK_STATUS:
        case SOUND_OBJ_BOBOMB_WALK & ~SOUNDARGS_MASK_STATUS:
        case SOUND_OBJ_KOOPA_WALK & ~SOUNDARGS_MASK_STATUS:
        case SOUND_OBJ_KOOPA_THE_QUICK_WALK & ~SOUNDARGS_MASK_STATUS:
        case SOUND_OBJ_BULLY_WALK_SMALL & ~SOUNDARGS_MASK_STATUS:
        case SOUND_OBJ_BULLY_WALK_LARGE & ~SOUNDARGS_MASK_STATUS:
        case SOUND_OBJ_SKEETER_WALK & ~SOUNDARGS_MASK_STATUS:
        case SOUND_GENERAL_QUIET_BUBBLE & ~SOUNDARGS_MASK_STATUS:
            return TRUE;
        default:
            return FALSE;
    }
}

static u32 sound_budget_priority(struct SoundCharacteristics *sound) {
    u32 priority = sound->priority;
    // A modest bias keeps a playing loop unless a meaningfully better source arrives.
    if (!(sound->soundBits & SOUND_DISCRETE) && sound->soundStatus == SOUND_STATUS_PLAYING) {
        return priority > SFX_LOOP_PRIORITY_BONUS ? priority - SFX_LOOP_PRIORITY_BONUS : 0;
    }
    return priority;
}

static void apply_sound_source_budget(void) {
    if (!(gEmulator & EMU_CONSOLE)) {
        return;
    }
    u8 allowed[SOUND_BANK_COUNT] = { 0 };
    s32 count = 0;
    s32 protectedCount = 0;
    for (s32 bank = 0; bank < SOUND_BANK_COUNT; bank++) {
        u8 index = sCurrentSound[bank][0];
        if (index == 0xff || sSoundBanks[bank][index].soundStatus == SOUND_STATUS_STOPPED) {
            continue;
        }
        count++;
        if (!sound_budget_can_drop(&sSoundBanks[bank][index])) {
            allowed[bank] = TRUE;
            protectedCount++;
        }
    }
    // Quiet scenes need no ranking or channel writes.
    if (count <= SFX_SOURCE_BUDGET) {
        return;
    }
    for (s32 slot = protectedCount; slot < SFX_SOURCE_BUDGET; slot++) {
        s32 bestBank = -1;
        u32 bestPriority = ~0u;
        for (s32 bank = 0; bank < SOUND_BANK_COUNT; bank++) {
            u8 index = sCurrentSound[bank][0];
            if (allowed[bank] || index == 0xff
                || sSoundBanks[bank][index].soundStatus == SOUND_STATUS_STOPPED) {
                continue;
            }
            u32 priority = sound_budget_priority(&sSoundBanks[bank][index]);
            if (bestBank < 0 || priority < bestPriority) {
                bestBank = bank;
                bestPriority = priority;
            }
        }
        if (bestBank < 0) {
            break;
        }
        allowed[bestBank] = TRUE;
    }
    u8 channelIndex = 0;
    for (s32 bank = 0; bank < SOUND_BANK_COUNT; bank++) {
        u8 index = sCurrentSound[bank][0];
        if (!allowed[bank] && index != 0xff) {
            struct SoundCharacteristics *sound = &sSoundBanks[bank][index];
            // Use the native SFX script stop signal, including an old bank source
            // replaced by the native selector before this new winner was rejected.
            gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->soundScriptIO[0] = 0;
            if (sound->soundStatus == SOUND_STATUS_PLAYING) {
                update_background_music_after_sound(bank, index);
                if (sound->soundBits & SOUND_DISCRETE) {
                    sound->soundBits = NO_SOUND;
                    sound->soundStatus = SOUND_STATUS_STOPPED;
                    delete_sound_from_bank(bank, index);
                } else {
                    sound->soundBits =
                        (sound->soundBits & ~SOUNDARGS_MASK_STATUS) | SOUND_STATUS_WAITING;
                    sound->soundStatus = SOUND_STATUS_WAITING;
                }
            }
            // Pending one-shots and refreshed loops stay on the native bank list;
            // the next native selection handles their freshness and possible retry.
            sCurrentSound[bank][0] = 0xff;
        }
        channelIndex += sMaxChannelsForSoundBank[bank];
    }
}
#endif

/**
 * Called from threads: thread4_sound, thread5_game_loop (EU and SH only)
 */
static void update_game_sound(void) {
    u8 soundStatus;
    u8 i;
    u8 soundId;
    u8 bank;
    u8 channelIndex = 0;
    u8 processingBank;
    u8 soundIndex;
#if defined(VERSION_JP) || defined(VERSION_US)
    f32 value;
#endif

    process_all_sound_requests();
    process_level_music_dynamics();

    if (gSequencePlayers[SEQ_PLAYER_SFX].channels[0] == &gSequenceChannelNone) {
        return;
    }

#if SFX_BUDGET_TRIAL
    for (bank = 0; bank < SOUND_BANK_COUNT; bank++) {
        select_current_sounds(bank);
    }
    apply_sound_source_budget();
#endif

    for (bank = 0; bank < SOUND_BANK_COUNT; bank++) {
#if !SFX_BUDGET_TRIAL
        select_current_sounds(bank);
#endif
        for (i = 0; i < MAX_CHANNELS_PER_SOUND_BANK; i++) {
            soundIndex = sCurrentSound[bank][i];

            if (soundIndex < 0xff
                && sSoundBanks[bank][soundIndex].soundStatus != SOUND_STATUS_STOPPED) {
                soundStatus = sSoundBanks[bank][soundIndex].soundBits & SOUNDARGS_MASK_STATUS;
                soundId = (sSoundBanks[bank][soundIndex].soundBits >> SOUNDARGS_SHIFT_SOUNDID);
                // Preserve menu mixing for jingles moved to coin/reward banks.
                processingBank = (sSoundBanks[bank][soundIndex].soundBits & SOUND_MENU_STYLE)
                                     ? SOUND_BANK_MENU
                                     : bank;

                sSoundBanks[bank][soundIndex].soundStatus = soundStatus;

                if (soundStatus == SOUND_STATUS_WAITING) {
                    struct SequenceChannel *channel =
                        gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex];
                    if (sSoundBanks[bank][soundIndex].soundBits & SOUND_LOWER_BACKGROUND_MUSIC) {
                        sSoundBanksThatLowerBackgroundMusic |= 1 << bank;
                        begin_background_music_fade(50);
                    }

                    // Set sound status to PLAYING
                    sSoundBanks[bank][soundIndex].soundBits++;
                    sSoundBanks[bank][soundIndex].soundStatus = SOUND_STATUS_PLAYING;

                    // Begin playing the sound
                    // Only a voice that reaches playback advances the history.
                    // Keep the requested ID in the bank for cancellation and rumble.
                    channel->soundScriptIO[4] =
                        bank == SOUND_BANK_VOICE ? start_jump_voice(soundId) : soundId;
#ifdef VERSION_SH
                    if (bank == SOUND_BANK_VOICE) {
                        channel->changes.as_bitfields.volume = TRUE;
                    }
#endif
                    channel->soundScriptIO[0] = 1;
                    channel->stopScript = FALSE;
                    if (sSoundBanks[bank][soundIndex].rumbleTime > 0) {
                        queue_rumble_for_sound(sSoundBanks[bank][soundIndex].rumbleTime,
                                               sSoundBanks[bank][soundIndex].rumbleLevel,
                                               sSoundBanks[bank][soundIndex].soundBits,
                                               sSoundBanks[bank][soundIndex].x);
                        sSoundBanks[bank][soundIndex].rumbleTime = 0;
                    }

                    switch (processingBank) {
                        case SOUND_BANK_MOVING:
                            if (!(sSoundBanks[bank][soundIndex].soundBits & SOUND_CONSTANT_FREQUENCY)) {
                                if (sSoundMovingSpeed[bank] > 8) {
#if defined(VERSION_EU) || defined(VERSION_SH)
                                    func_802ad728(
                                        0x02020000 | ((channelIndex & 0xff) << 8),
                                        get_sound_volume(bank, soundIndex, VOLUME_RANGE_UNK1));
#else
                                    value = get_sound_volume(bank, soundIndex, VOLUME_RANGE_UNK1);
                                    gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->volume =
                                        value;
#endif
                                } else {
#if defined(VERSION_EU) || defined(VERSION_SH)
                                    func_802ad728(0x02020000 | ((channelIndex & 0xff) << 8),
                                                  get_sound_volume(bank, soundIndex, VOLUME_RANGE_UNK1)
                                                      * ((sSoundMovingSpeed[bank] + 8.0f) / 16));
#else
                                    value = get_sound_volume(bank, soundIndex, VOLUME_RANGE_UNK1);
                                    gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->volume =
                                        (sSoundMovingSpeed[bank] + 8.0f) / 16 * value;
#endif
                                }
#if defined(VERSION_EU) || defined(VERSION_SH)
                                func_802ad770(0x03020000 | ((channelIndex & 0xff) << 8),
                                              get_sound_pan(*sSoundBanks[bank][soundIndex].x,
                                                            *sSoundBanks[bank][soundIndex].z));
#else
                                gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->pan =
                                    get_sound_pan(*sSoundBanks[bank][soundIndex].x,
                                                  *sSoundBanks[bank][soundIndex].z);
#endif

                                if ((sSoundBanks[bank][soundIndex].soundBits & SOUNDARGS_MASK_SOUNDID)
                                    == (SOUND_MOVING_FLYING & SOUNDARGS_MASK_SOUNDID)) {
#if defined(VERSION_EU) || defined(VERSION_SH)
                                    func_802ad728(0x04020000 | ((channelIndex & 0xff) << 8),
                                                  get_sound_freq_scale(bank, soundIndex)
                                                      + ((f32) sSoundMovingSpeed[bank] / 80.0f));
#else
                                    value = get_sound_freq_scale(bank, soundIndex);
                                    gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->freqScale =
                                        ((f32) sSoundMovingSpeed[bank] / 80.0f) + value;
#endif
                                } else {
#if defined(VERSION_EU) || defined(VERSION_SH)
                                    func_802ad728(0x04020000 | ((channelIndex & 0xff) << 8),
                                                  get_sound_freq_scale(bank, soundIndex)
                                                      + ((f32) sSoundMovingSpeed[bank] / 400.0f));
#else
                                    value = get_sound_freq_scale(bank, soundIndex);
                                    gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->freqScale =
                                        ((f32) sSoundMovingSpeed[bank] / 400.0f) + value;
#endif
                                }
#if defined(VERSION_EU) || defined(VERSION_SH)
                                func_802ad770(0x05020000 | ((channelIndex & 0xff) << 8),
                                              get_sound_reverb(bank, soundIndex, channelIndex));
#else
                                gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->reverbVol =
                                    get_sound_reverb(bank, soundIndex, channelIndex);
#endif

                                break;
                            }
                        // fallthrough
                        case SOUND_BANK_MENU:
#if defined(VERSION_EU) || defined(VERSION_SH)
                            func_802ad728(0x02020000 | ((channelIndex & 0xff) << 8), 1);
                            func_802ad770(0x03020000 | ((channelIndex & 0xff) << 8), 64);
                            func_802ad728(0x04020000 | ((channelIndex & 0xff) << 8),
                                          get_sound_freq_scale(bank, soundIndex));
#else
                            gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->volume = 1.0f;
                            gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->pan = 0.5f;
                            gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->freqScale =
                                gConfig.audioFrequency;
#endif
                            break;
                        case SOUND_BANK_ACTION:
                        case SOUND_BANK_VOICE:
#if defined(VERSION_EU) || defined(VERSION_SH)
                            func_802ad770(0x05020000 | ((channelIndex & 0xff) << 8),
                                          get_sound_reverb(bank, soundIndex, channelIndex));
                            func_802ad728(0x02020000 | ((channelIndex & 0xff) << 8),
                                          get_sound_volume(bank, soundIndex, VOLUME_RANGE_UNK1));
                            func_802ad770(0x03020000 | ((channelIndex & 0xff) << 8),
                                          get_sound_pan(*sSoundBanks[bank][soundIndex].x,
                                                        *sSoundBanks[bank][soundIndex].z)
                                                  * 127.0f
                                              + 0.5f);
                            func_802ad728(0x04020000 | ((channelIndex & 0xff) << 8),
                                          get_sound_freq_scale(bank, soundIndex));
#else
                            gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->volume =
                                get_sound_volume(bank, soundIndex, VOLUME_RANGE_UNK1);
                            gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->pan =
                                get_sound_pan(*sSoundBanks[bank][soundIndex].x,
                                              *sSoundBanks[bank][soundIndex].z);
                            gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->freqScale =
                                get_sound_freq_scale(bank, soundIndex);
                            gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->reverbVol =
                                get_sound_reverb(bank, soundIndex, channelIndex);
#endif
                            break;
                        default:
#if defined(VERSION_EU) || defined(VERSION_SH)
                            func_802ad770(0x05020000 | ((channelIndex & 0xff) << 8),
                                          get_sound_reverb(bank, soundIndex, channelIndex));
                            func_802ad728(0x02020000 | ((channelIndex & 0xff) << 8),
                                          get_sound_volume(bank, soundIndex, VOLUME_RANGE_UNK2));
                            func_802ad770(0x03020000 | ((channelIndex & 0xff) << 8),
                                          get_sound_pan(*sSoundBanks[bank][soundIndex].x,
                                                        *sSoundBanks[bank][soundIndex].z)
                                                  * 127.0f
                                              + 0.5f);
                            func_802ad728(0x04020000 | ((channelIndex & 0xff) << 8),
                                          get_sound_freq_scale(bank, soundIndex));
#else
                            gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->reverbVol =
                                get_sound_reverb(bank, soundIndex, channelIndex);
                            gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->volume =
                                get_sound_volume(bank, soundIndex, VOLUME_RANGE_UNK2);
                            gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->pan =
                                get_sound_pan(*sSoundBanks[bank][soundIndex].x,
                                              *sSoundBanks[bank][soundIndex].z);
                            gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->freqScale =
                                get_sound_freq_scale(bank, soundIndex);
#endif
                            break;
                    }
                } else if (gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->layers[0] == NULL) {
                    update_background_music_after_sound(bank, soundIndex);
                    sSoundBanks[bank][soundIndex].soundStatus = SOUND_STATUS_STOPPED;
                    delete_sound_from_bank(bank, soundIndex);
                } else if (soundStatus == SOUND_STATUS_STOPPED
                           && gSequencePlayers[SEQ_PLAYER_SFX]
                                      .channels[channelIndex]
                                      ->layers[0]
                                      ->finished
                                  == FALSE) {
                    update_background_music_after_sound(bank, soundIndex);
                    gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->soundScriptIO[0] = 0;
                    delete_sound_from_bank(bank, soundIndex);
                }
                // If sound has finished playing, then delete it
                // @bug (JP sound glitch) On JP, ...->layers[0] has not been checked for null,
                // so this access can crash if an earlier layer allocation failed due to too
                // many sounds playing at once. This crash is comparatively common; RTA
                // speedrunners even have a setup for avoiding it within the SSL pyramid:
                // https://www.youtube.com/watch?v=QetyTgbQxcw
                else if (gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->layers[0]->enabled
                         == FALSE) {
                    update_background_music_after_sound(bank, soundIndex);
                    sSoundBanks[bank][soundIndex].soundStatus = SOUND_STATUS_STOPPED;
                    delete_sound_from_bank(bank, soundIndex);
                } else {
                    // Exactly the same code as before. Unfortunately we can't
                    // make a macro out of this, because then everything ends up
                    // on the same line after preprocessing, and the compiler,
                    // somehow caring about line numbers, makes it not match (it
                    // computes function arguments in the wrong order).
                    switch (processingBank) {
                        case SOUND_BANK_MOVING:
                            if (!(sSoundBanks[bank][soundIndex].soundBits & SOUND_CONSTANT_FREQUENCY)) {
                                if (sSoundMovingSpeed[bank] > 8) {
#if defined(VERSION_EU) || defined(VERSION_SH)
                                    func_802ad728(
                                        0x02020000 | ((channelIndex & 0xff) << 8),
                                        get_sound_volume(bank, soundIndex, VOLUME_RANGE_UNK1));
#else
                                    value = get_sound_volume(bank, soundIndex, VOLUME_RANGE_UNK1);
                                    gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->volume =
                                        value;
#endif
                                } else {
#if defined(VERSION_EU) || defined(VERSION_SH)
                                    func_802ad728(0x02020000 | ((channelIndex & 0xff) << 8),
                                                  get_sound_volume(bank, soundIndex, VOLUME_RANGE_UNK1)
                                                      * ((sSoundMovingSpeed[bank] + 8.0f) / 16));
#else
                                    value = get_sound_volume(bank, soundIndex, VOLUME_RANGE_UNK1);
                                    gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->volume =
                                        (sSoundMovingSpeed[bank] + 8.0f) / 16 * value;
#endif
                                }
#if defined(VERSION_EU) || defined(VERSION_SH)
                                func_802ad770(0x03020000 | ((channelIndex & 0xff) << 8),
                                              get_sound_pan(*sSoundBanks[bank][soundIndex].x,
                                                            *sSoundBanks[bank][soundIndex].z));
#else
                                gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->pan =
                                    get_sound_pan(*sSoundBanks[bank][soundIndex].x,
                                                  *sSoundBanks[bank][soundIndex].z);
#endif

                                if ((sSoundBanks[bank][soundIndex].soundBits & SOUNDARGS_MASK_SOUNDID)
                                    == (SOUND_MOVING_FLYING & SOUNDARGS_MASK_SOUNDID)) {
#if defined(VERSION_EU) || defined(VERSION_SH)
                                    func_802ad728(0x04020000 | ((channelIndex & 0xff) << 8),
                                                  get_sound_freq_scale(bank, soundIndex)
                                                      + ((f32) sSoundMovingSpeed[bank] / 80.0f));
#else
                                    value = get_sound_freq_scale(bank, soundIndex);
                                    gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->freqScale =
                                        ((f32) sSoundMovingSpeed[bank] / 80.0f) + value;
#endif
                                } else {
#if defined(VERSION_EU) || defined(VERSION_SH)
                                    func_802ad728(0x04020000 | ((channelIndex & 0xff) << 8),
                                                  get_sound_freq_scale(bank, soundIndex)
                                                      + ((f32) sSoundMovingSpeed[bank] / 400.0f));
#else
                                    value = get_sound_freq_scale(bank, soundIndex);
                                    gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->freqScale =
                                        ((f32) sSoundMovingSpeed[bank] / 400.0f) + value;
#endif
                                }
#if defined(VERSION_EU) || defined(VERSION_SH)
                                func_802ad770(0x05020000 | ((channelIndex & 0xff) << 8),
                                              get_sound_reverb(bank, soundIndex, channelIndex));
#else
                                gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->reverbVol =
                                    get_sound_reverb(bank, soundIndex, channelIndex);
#endif

                                break;
                            }
                        // fallthrough
                        case SOUND_BANK_MENU:
#if defined(VERSION_EU) || defined(VERSION_SH)
                            func_802ad728(0x02020000 | ((channelIndex & 0xff) << 8), 1);
                            func_802ad770(0x03020000 | ((channelIndex & 0xff) << 8), 64);
                            func_802ad728(0x04020000 | ((channelIndex & 0xff) << 8),
                                          get_sound_freq_scale(bank, soundIndex));
#else
                            gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->volume = 1.0f;
                            gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->pan = 0.5f;
                            gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->freqScale =
                                gConfig.audioFrequency;
#endif
                            break;
                        case SOUND_BANK_ACTION:
                        case SOUND_BANK_VOICE:
#if defined(VERSION_EU) || defined(VERSION_SH)
                            func_802ad770(0x05020000 | ((channelIndex & 0xff) << 8),
                                          get_sound_reverb(bank, soundIndex, channelIndex));
                            func_802ad728(0x02020000 | ((channelIndex & 0xff) << 8),
                                          get_sound_volume(bank, soundIndex, VOLUME_RANGE_UNK1));
                            func_802ad770(0x03020000 | ((channelIndex & 0xff) << 8),
                                          get_sound_pan(*sSoundBanks[bank][soundIndex].x,
                                                        *sSoundBanks[bank][soundIndex].z)
                                                  * 127.0f
                                              + 0.5f);
                            func_802ad728(0x04020000 | ((channelIndex & 0xff) << 8),
                                          get_sound_freq_scale(bank, soundIndex));
#else
                            gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->volume =
                                get_sound_volume(bank, soundIndex, VOLUME_RANGE_UNK1);
                            gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->pan =
                                get_sound_pan(*sSoundBanks[bank][soundIndex].x,
                                              *sSoundBanks[bank][soundIndex].z);
                            gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->freqScale =
                                get_sound_freq_scale(bank, soundIndex);
                            gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->reverbVol =
                                get_sound_reverb(bank, soundIndex, channelIndex);
#endif
                            break;
                        default:
#if defined(VERSION_EU) || defined(VERSION_SH)
                            func_802ad770(0x05020000 | ((channelIndex & 0xff) << 8),
                                          get_sound_reverb(bank, soundIndex, channelIndex));
                            func_802ad728(0x02020000 | ((channelIndex & 0xff) << 8),
                                          get_sound_volume(bank, soundIndex, VOLUME_RANGE_UNK2));
                            func_802ad770(0x03020000 | ((channelIndex & 0xff) << 8),
                                          get_sound_pan(*sSoundBanks[bank][soundIndex].x,
                                                        *sSoundBanks[bank][soundIndex].z)
                                                  * 127.0f
                                              + 0.5f);
                            func_802ad728(0x04020000 | ((channelIndex & 0xff) << 8),
                                          get_sound_freq_scale(bank, soundIndex));
#else
                            gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->reverbVol =
                                get_sound_reverb(bank, soundIndex, channelIndex);
                            gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->volume =
                                get_sound_volume(bank, soundIndex, VOLUME_RANGE_UNK2);
                            gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->pan =
                                get_sound_pan(*sSoundBanks[bank][soundIndex].x,
                                              *sSoundBanks[bank][soundIndex].z);
                            gSequencePlayers[SEQ_PLAYER_SFX].channels[channelIndex]->freqScale =
                                get_sound_freq_scale(bank, soundIndex);
#endif
                            break;
                    }
                }
            }

            // Increment to the next channel that this bank owns
            channelIndex++;
        }

        // Increment to the first channel index of the next bank
        // (In practice sUsedChannelsForSoundBank[i] = sMaxChannelsForSoundBank[i] = 1, so this
        // doesn't do anything)
        channelIndex += sMaxChannelsForSoundBank[bank] - sUsedChannelsForSoundBank[bank];
    }
}

/**
 * Called from threads: thread4_sound, thread5_game_loop
 */
static void seq_player_play_sequence(u8 player, u8 seqId, u16 arg2) {
    u8 targetVolume;
    u8 i;

    if (player != SEQ_PLAYER_SFX && ttc_clock_is_broken()) {
        return;
    }
    if (!jrb_simpleflips_music_allowed(player, seqId)) {
        return;
    }

    if (player == SEQ_PLAYER_LEVEL) {
        sBbhBackgroundMusicStopped = FALSE;
        sCurrentBackgroundMusicSeqId = seqId & SEQ_BASE_ID;
        sBackgroundMusicForDynamics = SEQUENCE_NONE;
        sCurrentMusicDynamic = 0xff;
        sMusicDynamicDelay = 2;
    }

    for (i = 0; i < CHANNELS_MAX; i++) {
        D_80360928[player][i].remainingFrames = 0;
    }

#if defined(VERSION_EU) || defined(VERSION_SH)
    func_802ad770(0x46000000 | ((u8) (u32) player) << 16, seqId & SEQ_VARIATION);
    func_802ad74c(0x82000000 | ((u8) (u32) player) << 16 | ((u8) (seqId & SEQ_BASE_ID)) << 8, arg2);

    if (player == SEQ_PLAYER_LEVEL) {
        targetVolume = begin_background_music_fade(0);
        if (targetVolume != 0xff && !sBbhBackgroundMusicStopped) {
            gSequencePlayers[SEQ_PLAYER_LEVEL].fadeVolumeScale = (f32) targetVolume / 127.0f;
        }
    }
#else

    gSequencePlayers[player].seqVariation = seqId & SEQ_VARIATION;
    load_sequence(player, seqId & SEQ_BASE_ID, 0);

    if (player == SEQ_PLAYER_LEVEL) {
        targetVolume = begin_background_music_fade(0);
        if (targetVolume != 0xff && !sBbhBackgroundMusicStopped) {
            gSequencePlayers[SEQ_PLAYER_LEVEL].state = SEQUENCE_PLAYER_STATE_4;
            gSequencePlayers[SEQ_PLAYER_LEVEL].fadeVolume = (f32) targetVolume / 127.0f;
        }
    } else {
        func_8031D690(player, arg2);
    }
#endif
}

/**
 * Called from threads: thread5_game_loop
 */
void seq_player_fade_out(u8 player, u16 fadeDuration) {
#if defined(VERSION_EU) || defined(VERSION_SH)
#ifdef VERSION_EU
    u32 fd = fadeDuration;
#else
    s32 fd = fadeDuration; // will also match if we change function signature func_802ad74c to use s32
                           // as arg1
#endif
    if (!player) {
        sCurrentBackgroundMusicSeqId = SEQUENCE_NONE;
    }
    func_802ad74c(0x83000000 | (player & 0xff) << 16, fd);
#else
    if (player == SEQ_PLAYER_LEVEL) {
        sCurrentBackgroundMusicSeqId = SEQUENCE_NONE;
    }
    seq_player_fade_to_zero_volume(player, fadeDuration);
#endif
}

/**
 * Called from threads: thread5_game_loop
 */
void fade_volume_scale(u8 player, u8 targetScale, u16 fadeDuration) {
    u8 i;
    for (i = 0; i < CHANNELS_MAX; i++) {
        fade_channel_volume_scale(player, i, targetScale, fadeDuration);
    }
}

/**
 * Called from threads: thread3_main, thread4_sound, thread5_game_loop
 */
static void fade_channel_volume_scale(u8 player, u8 channelIndex, u8 targetScale, u16 fadeDuration) {
    struct ChannelVolumeScaleFade *temp;

    if (gSequencePlayers[player].channels[channelIndex] != &gSequenceChannelNone) {
        temp = &D_80360928[player][channelIndex];
        temp->remainingFrames = fadeDuration;
        temp->velocity = ((f32) (targetScale / 127.0f)
                          - gSequencePlayers[player].channels[channelIndex]->volumeScale)
                         / fadeDuration;
        temp->target = targetScale;
        temp->current = gSequencePlayers[player].channels[channelIndex]->volumeScale;
    }
}

/**
 * Called from threads: thread4_sound, thread5_game_loop (EU only)
 */
static void func_8031F96C(u8 player) {
    u8 i;

    // Loop over channels
    for (i = 0; i < CHANNELS_MAX; i++) {
        if (gSequencePlayers[player].channels[i] != &gSequenceChannelNone
            && D_80360928[player][i].remainingFrames != 0) {
            D_80360928[player][i].current += D_80360928[player][i].velocity;
#if defined(VERSION_EU) || defined(VERSION_SH)
            func_802ad728(0x01000000 | (player & 0xff) << 16 | (i & 0xff) << 8,
                          D_80360928[player][i].current);
#else
            gSequencePlayers[player].channels[i]->volumeScale = D_80360928[player][i].current;
#endif
            D_80360928[player][i].remainingFrames--;
            if (D_80360928[player][i].remainingFrames == 0) {
#if defined(VERSION_EU) || defined(VERSION_SH)
                func_802ad728((0x01000000 | ((player & 0xFF) << 16) | ((i & 0xFF) << 8)),
                              (FLOAT_CAST(D_80360928[player][i].target) / 127.0f));
#else
                gSequencePlayers[player].channels[i]->volumeScale =
                    D_80360928[player][i].target / 127.0f;
#endif
            }
        }
    }
}

/**
 * Called from threads: thread4_sound, thread5_game_loop (EU only)
 */
void process_level_music_dynamics(void) {
    u16 tempBits;
    u8 condIndex;
    u8 i, j;
    s16 conditionValues[8];
    u8 conditionTypes[8];
    s16 dur1, dur2;
    u16 bit;

    func_8031F96C(0);
    func_8031F96C(2);
    func_80320ED8();
    if (sMusicDynamicDelay != 0) {
        sMusicDynamicDelay--;
    } else {
        sBackgroundMusicForDynamics = sCurrentBackgroundMusicSeqId;
    }

    if (sBackgroundMusicForDynamics != sLevelDynamics[gCurrLevelNum][0]) {
        return;
    }

    u32 conditionBits = sLevelDynamics[gCurrLevelNum][1] & 0xFF00;
    u8 musicDynIndex = (u8) sLevelDynamics[gCurrLevelNum][1] & 0xFF;
    i = 2;
    while (conditionBits & 0xff00) {
        j = 0;
        condIndex = 0;
        bit = 0x8000;
        while (j < 8) {
            if (conditionBits & bit) {
                conditionValues[condIndex] = sLevelDynamics[gCurrLevelNum][i++];
                conditionTypes[condIndex] = j;
                condIndex++;
            }

            j++;
            bit = bit >> 1;
        }

        for (j = 0; j < condIndex; j++) {
            switch (conditionTypes[j]) {
                case MARIO_X_GE: {
                    if (((s16) gMarioStates[0].pos[0]) < conditionValues[j]) {
                        j = condIndex + 1;
                    }
                    break;
                }
                case MARIO_Y_GE: {
                    if (((s16) gMarioStates[0].pos[1]) < conditionValues[j]) {
                        j = condIndex + 1;
                    }
                    break;
                }
                case MARIO_Z_GE: {
                    if (((s16) gMarioStates[0].pos[2]) < conditionValues[j]) {
                        j = condIndex + 1;
                    }
                    break;
                }
                case MARIO_X_LT: {
                    if (((s16) gMarioStates[0].pos[0]) >= conditionValues[j]) {
                        j = condIndex + 1;
                    }
                    break;
                }
                case MARIO_Y_LT: {
                    if (((s16) gMarioStates[0].pos[1]) >= conditionValues[j]) {
                        j = condIndex + 1;
                    }
                    break;
                }
                case MARIO_Z_LT: {
                    if (((s16) gMarioStates[0].pos[2]) >= conditionValues[j]) {
                        j = condIndex + 1;
                    }
                    break;
                }
                case MARIO_IS_IN_AREA: {
                    if (gCurrAreaIndex != conditionValues[j]) {
                        j = condIndex + 1;
                    }
                    break;
                }
                case MARIO_IS_IN_ROOM: {
                    if (gMarioCurrentRoom != conditionValues[j]) {
                        j = condIndex + 1;
                    }
                    break;
                }
            }
        }

        if (j == condIndex) {
            // The area matches. Break out of the loop.
            tempBits = 0;
        } else {
            tempBits = sLevelDynamics[gCurrLevelNum][i] & 0xff00;
            musicDynIndex = sLevelDynamics[gCurrLevelNum][i] & 0xff;
            i++;
        }

        conditionBits = tempBits;
    }

    if (sCurrentMusicDynamic != musicDynIndex) {
        tempBits = 1;
        if (sCurrentMusicDynamic == 0xff) {
            dur1 = 1;
            dur2 = 1;
        } else {
            dur1 = sMusicDynamics[musicDynIndex].dur1;
            dur2 = sMusicDynamics[musicDynIndex].dur2;
        }

        for (i = 0; i < CHANNELS_MAX; i++) {
            conditionBits = tempBits;
            if (sMusicDynamics[musicDynIndex].bits1 & conditionBits) {
                fade_channel_volume_scale(SEQ_PLAYER_LEVEL, i, sMusicDynamics[musicDynIndex].volScale1,
                                          dur1);
            }
            if (sMusicDynamics[musicDynIndex].bits2 & conditionBits) {
                fade_channel_volume_scale(SEQ_PLAYER_LEVEL, i, sMusicDynamics[musicDynIndex].volScale2,
                                          dur2);
            }
            tempBits = conditionBits << 1;
        }

        sCurrentMusicDynamic = musicDynIndex;
    }
}

UNUSED void unused_8031FED0(u8 player, u32 bits, s8 arg2) {
    u8 i;

    if (arg2 < 0) {
        arg2 = -arg2;
    }

    for (i = 0; i < CHANNELS_MAX; i++) {
        if (gSequencePlayers[player].channels[i] != &gSequenceChannelNone) {
            if ((bits & 0x3) == 0) {
                gSequencePlayers[player].channels[i]->volumeScale = 1.0f;
            } else if ((bits & 0x1) != 0) {
                gSequencePlayers[player].channels[i]->volumeScale = ((f32) arg2 / 127.0f);
            } else {
                gSequencePlayers[player].channels[i]->volumeScale = (1.0f - ((f32) arg2 / 127.0f));
            }
        }
        bits >>= 2;
    }
}

/**
 * Lower a sequence player's volume over fadeDuration frames.
 * If player is SEQ_PLAYER_LEVEL (background music), the given percentage is ignored
 * and a max target volume of 40 is used.
 *
 * Called from threads: thread5_game_loop
 */
void seq_player_lower_volume(u8 player, u16 fadeDuration, u8 percentage) {
    if (player == SEQ_PLAYER_LEVEL) {
        sLowerBackgroundMusicVolume = TRUE;
        begin_background_music_fade(fadeDuration);
    } else if (gSequencePlayers[player].enabled == TRUE) {
        seq_player_fade_to_percentage_of_volume(player, fadeDuration, percentage);
    }
}

/**
 * Remove the lowered volume constraint set by seq_player_lower_volume.
 * If player is SEQ_PLAYER_LEVEL (background music), the music won't necessarily
 * raise back to normal volume if other constraints have been set, e.g.
 * sBackgroundMusicTargetVolume.
 *
 * Called from threads: thread5_game_loop
 */
void seq_player_unlower_volume(u8 player, u16 fadeDuration) {
    sLowerBackgroundMusicVolume = FALSE;
    if (player == SEQ_PLAYER_LEVEL) {
        if (gSequencePlayers[player].state != SEQUENCE_PLAYER_STATE_FADE_OUT) {
            begin_background_music_fade(fadeDuration);
        }
    } else {
        if (gSequencePlayers[player].enabled == TRUE) {
            seq_player_fade_to_normal_volume(player, fadeDuration);
        }
    }
}

s32 audio_should_stop_bbh_background_music(void) {
    return sBbhBackgroundMusicStopped;
}

// Stop the inaudible BBH track through native fade/voice cleanup, retaining its queue entry.
static s32 update_bbh_background_music(u8 targetVolume, u16 fadeDuration) {
    struct SequencePlayer *player = &gSequencePlayers[SEQ_PLAYER_LEVEL];
    if (gCurrLevelNum == LEVEL_BBH && sCurrentBackgroundMusicSeqId == SEQ_LEVEL_SPOOKY
        && D_80332120 == SEQ_EVENT_MERRY_GO_ROUND && targetVolume == 0) {
        if (!sBbhBackgroundMusicStopped) {
            sBbhBackgroundMusicStopped = TRUE;
#if defined(VERSION_EU) || defined(VERSION_SH)
            func_802ad74c(0x83000000 | (AUDIO_BBH_BACKGROUND_STOP << 8), fadeDuration);
#else
            seq_player_fade_out(SEQ_PLAYER_LEVEL, fadeDuration);
            sCurrentBackgroundMusicSeqId = SEQ_LEVEL_SPOOKY;
#endif
        }
        return TRUE;
    }
    if (sBbhBackgroundMusicStopped) {
        sBbhBackgroundMusicStopped = FALSE;
        if (sCurrentBackgroundMusicSeqId == SEQ_LEVEL_SPOOKY) {
            if (!player->enabled) {
#if defined(VERSION_EU) || defined(VERSION_SH)
                // The queued load resets fade state; restore its scale after loading.
                seq_player_play_sequence(SEQ_PLAYER_LEVEL, SEQ_LEVEL_SPOOKY, fadeDuration);
                func_802ad728(0x41000000, targetVolume == 0xff ? 1.0f : (f32) targetVolume / 127.0f);
                return FALSE;
#else
                seq_player_play_sequence(SEQ_PLAYER_LEVEL, SEQ_LEVEL_SPOOKY, 0);
                player->fadeVolume = 0.0f;
#endif
            }
            // Cancel an unfinished fade-out when Mario leaves the enclosure quickly.
            player->state = SEQUENCE_PLAYER_STATE_0;
        }
    }
    return FALSE;
}

/**
 * Begin a volume fade to adjust the background music to the correct volume.
 * The target volume is determined by global variables like sBackgroundMusicTargetVolume
 * and sLowerBackgroundMusicVolume.
 * If none of the relevant global variables are set, then the default background music
 * volume for the sequence is used.
 *
 * Called from threads: thread3_main, thread4_sound, thread5_game_loop
 */
static u8 begin_background_music_fade(u16 fadeDuration) {
    u8 targetVolume = 0xff;

    if (sCurrentBackgroundMusicSeqId == SEQUENCE_NONE
        || sCurrentBackgroundMusicSeqId == SEQ_EVENT_CUTSCENE_CREDITS) {
        return 0xff;
    }

    if (gSequencePlayers[SEQ_PLAYER_LEVEL].volume == 0.0f && fadeDuration) {
        gSequencePlayers[SEQ_PLAYER_LEVEL].volume = gSequencePlayers[SEQ_PLAYER_LEVEL].fadeVolume;
    }

    if (sBackgroundMusicTargetVolume != TARGET_VOLUME_UNSET) {
        targetVolume = (sBackgroundMusicTargetVolume & TARGET_VOLUME_VALUE_MASK);
    }

    if (sBackgroundMusicMaxTargetVolume != TARGET_VOLUME_UNSET) {
        u8 maxTargetVolume = (sBackgroundMusicMaxTargetVolume & TARGET_VOLUME_VALUE_MASK);
        if (targetVolume > maxTargetVolume) {
            targetVolume = maxTargetVolume;
        }
    }

    if (sLowerBackgroundMusicVolume && targetVolume > 40) {
        targetVolume = 40;
    }

    if (sSoundBanksThatLowerBackgroundMusic && targetVolume > 20) {
        targetVolume = 20;
    }

    if (update_bbh_background_music(targetVolume, fadeDuration)) {
        return targetVolume;
    }

    if (gSequencePlayers[SEQ_PLAYER_LEVEL].enabled == TRUE) {
        if (targetVolume != 0xff) {
            seq_player_fade_to_target_volume(SEQ_PLAYER_LEVEL, fadeDuration, targetVolume);
        } else {
#if defined(VERSION_JP) || defined(VERSION_US)
            gSequencePlayers[SEQ_PLAYER_LEVEL].volume =
                gSequencePlayers[SEQ_PLAYER_LEVEL].volumeDefault;
#endif
            seq_player_fade_to_normal_volume(SEQ_PLAYER_LEVEL, fadeDuration);
        }
    }

    return targetVolume;
}

/**
 * Called from threads: thread5_game_loop
 */
void set_audio_muted(u8 muted) {
    u8 i;

    for (i = 0; i < SEQUENCE_PLAYERS; i++) {
#if defined(VERSION_EU) || defined(VERSION_SH)
        if (muted) {
            func_802ad74c(0xf1000000, 0);
        } else {
            func_802ad74c(0xf2000000, 0);
        }
#else
        gSequencePlayers[i].muted = muted;
#endif
    }
}

// Keep music sequences advancing while pause mutes gameplay sound effects.
void set_pause_sfx_muted(u8 muted) {
#if defined(VERSION_EU) || defined(VERSION_SH)
    func_802ad74c(0xf7000000, muted);
#else
    gSequencePlayers[SEQ_PLAYER_SFX].muted = muted;
#endif
}

/**
 * Called from threads: thread4_sound
 */
void sound_init(void) {
    u8 i, j;

    sLastJumpVoice = 0xFF;
    for (i = 0; i < SOUND_BANK_COUNT; i++) {
        // Set each sound in the bank to STOPPED
        for (j = 0; j < ARRAY_COUNT(sSoundBanks[0]); j++) {
            sSoundBanks[i][j].soundStatus = SOUND_STATUS_STOPPED;
        }

        // Remove current sounds
        for (j = 0; j < MAX_CHANNELS_PER_SOUND_BANK; j++) {
            sCurrentSound[i][j] = 0xff;
        }

        sSoundBankUsedListBack[i] = 0;
        sSoundBankFreeListFront[i] = 1;
        sNumSoundsInBank[i] = 0;
    }

    for (i = 0; i < SOUND_BANK_COUNT; i++) {
        // Set used list to empty
        sSoundBanks[i][0].prev = 0xff;
        sSoundBanks[i][0].next = 0xff;

        // Set free list to contain every sound slot
        for (j = 1; j < ARRAY_COUNT(sSoundBanks[0]) - 1; j++) {
            sSoundBanks[i][j].prev = j - 1;
            sSoundBanks[i][j].next = j + 1;
        }
        sSoundBanks[i][j].prev = j - 1;
        sSoundBanks[i][j].next = 0xff;
    }

    for (j = 0; j < SEQUENCE_PLAYERS; j++) {
        for (i = 0; i < CHANNELS_MAX; i++) {
            D_80360928[j][i].remainingFrames = 0;
        }
    }

    for (i = 0; i < MAX_BACKGROUND_MUSIC_QUEUE_SIZE; i++) {
        sBackgroundMusicQueue[i].priority = 0;
    }

    sound_banks_enable(SEQ_PLAYER_SFX, SOUND_BANKS_ALL_BITS);

    sBbhBackgroundMusicStopped = FALSE;
    sBackgroundMusicTargetVolume = TARGET_VOLUME_UNSET;
    sLowerBackgroundMusicVolume = FALSE;
    sSoundBanksThatLowerBackgroundMusic = 0;
    sCurrentBackgroundMusicSeqId = 0xff;
    sBackgroundMusicQueueSize = 0;
    sBackgroundMusicMaxTargetVolume = TARGET_VOLUME_UNSET;
    D_80332120 = 0;
    D_80332124 = 0;
    sNumProcessedSoundRequests = 0;
    sSoundRequestCount = 0;
}

// (unused)
void get_currently_playing_sound(u8 bank, u8 *numPlayingSounds, u8 *numSoundsInBank, u8 *soundId) {
    u8 i;
    u8 count = 0;

    for (i = 0; i < sMaxChannelsForSoundBank[bank]; i++) {
        if (sCurrentSound[bank][i] != 0xff) {
            count++;
        }
    }
    *numPlayingSounds = count;

    *numSoundsInBank = sNumSoundsInBank[bank];

    if (sCurrentSound[bank][0] != 0xff) {
        *soundId =
            (u8) (sSoundBanks[bank][sCurrentSound[bank][0]].soundBits >> SOUNDARGS_SHIFT_SOUNDID);
    } else {
        *soundId = 0xff;
    }
}

/**
 * Called from threads: thread5_game_loop
 */
void stop_sound(u32 soundBits, f32 *pos) {
    u8 bank = (soundBits & SOUNDARGS_MASK_BANK) >> SOUNDARGS_SHIFT_BANK;
    u8 soundIndex;
    u8 requestIndex;
    struct Sound *request;

    // A stop can arrive before the audio thread has processed play_sound.
    // Cancel matching queued requests as well as sounds already in the bank.
    for (requestIndex = sNumProcessedSoundRequests; requestIndex != sSoundRequestCount;
         requestIndex++) {
        request = &sSoundRequests[requestIndex];
        if ((u16) (soundBits >> SOUNDARGS_SHIFT_SOUNDID)
                == (u16) (request->soundBits >> SOUNDARGS_SHIFT_SOUNDID)
            && request->position == pos) {
            request->soundBits = NO_SOUND;
        }
    }

    soundIndex = sSoundBanks[bank][0].next;
    while (soundIndex != 0xff) {
        // If sound has same id and source position pointer
        if ((u16) (soundBits >> SOUNDARGS_SHIFT_SOUNDID)
                == (u16) (sSoundBanks[bank][soundIndex].soundBits >> SOUNDARGS_SHIFT_SOUNDID)
            && sSoundBanks[bank][soundIndex].x == pos) {

            // Mark sound for deletion
            update_background_music_after_sound(bank, soundIndex);
            sSoundBanks[bank][soundIndex].soundBits = NO_SOUND;
            soundIndex = 0xff; // break
        } else {
            soundIndex = sSoundBanks[bank][soundIndex].next;
        }
    }
    cancel_sound_rumble(soundBits, pos);
}

/**
 * Called from threads: thread5_game_loop
 */
void stop_sounds_from_source(f32 *pos) {
    u8 bank;
    u8 soundIndex;
    u8 requestIndex;

    // Object deletion can follow a final sound request in the same update.
    // Preserve that sound, but prevent rumble from starting after its source is gone.
    // Explicit stop_sound calls still cancel pending playback as well.
    for (requestIndex = sNumProcessedSoundRequests; requestIndex != sSoundRequestCount;
         requestIndex++) {
        if (sSoundRequests[requestIndex].position == pos) {
            sSoundRequests[requestIndex].rumbleTime = 0;
            sSoundRequests[requestIndex].rumbleLevel = 0;
        }
    }

    for (bank = 0; bank < SOUND_BANK_COUNT; bank++) {
        soundIndex = sSoundBanks[bank][0].next;
        while (soundIndex != 0xff) {
            if (sSoundBanks[bank][soundIndex].x == pos) {
                update_background_music_after_sound(bank, soundIndex);
                sSoundBanks[bank][soundIndex].soundBits = NO_SOUND;
            }
            soundIndex = sSoundBanks[bank][soundIndex].next;
        }
    }
    cancel_sound_rumble(NO_SOUND, pos);
}

/**
 * Called from threads: thread3_main, thread5_game_loop
 */
static void stop_continuous_sounds_in_bank(u8 bank) {
    u8 soundIndex = sSoundBanks[bank][0].next;
    u32 remaining = ARRAY_COUNT(sSoundBanks[bank]) - 1;

    // A crash can leave a cyclic or invalid link; shutdown must still reach RSP cleanup.
    while (soundIndex != 0xff && remaining-- != 0) {
        if (soundIndex == 0 || soundIndex >= ARRAY_COUNT(sSoundBanks[bank])) {
            break;
        }
        if (!(sSoundBanks[bank][soundIndex].soundBits & SOUND_DISCRETE)) {
            update_background_music_after_sound(bank, soundIndex);
            sSoundBanks[bank][soundIndex].soundBits = NO_SOUND;
        }
        soundIndex = sSoundBanks[bank][soundIndex].next;
    }
}

/**
 * Stop loops wherever they are routed, including mechanism timers and birds.
 * Discrete pickups, rewards, and warning pulses keep their normal lifetimes.
 * Called from threads: thread3_main, thread5_game_loop
 */
void stop_sounds_in_continuous_banks(void) {
    u8 bank;
    u8 requestIndex;

    for (requestIndex = sNumProcessedSoundRequests; requestIndex != sSoundRequestCount;
         requestIndex++) {
        if (!(sSoundRequests[requestIndex].soundBits & SOUND_DISCRETE)) {
            sSoundRequests[requestIndex].soundBits = NO_SOUND;
        }
    }
    for (bank = 0; bank < SOUND_BANK_COUNT; bank++) {
        stop_continuous_sounds_in_bank(bank);
    }
}

/**
 * Called from threads: thread3_main, thread5_game_loop
 */
void sound_banks_disable(UNUSED u8 player, u16 bankMask) {
    u8 i;

    for (i = 0; i < SOUND_BANK_COUNT; i++) {
        if (bankMask & 1) {
            sSoundBankDisabled[i] = TRUE;
        }
        bankMask = bankMask >> 1;
    }
}

/**
 * Called from threads: thread5_game_loop
 */
static void disable_all_sequence_players(void) {
    u8 i;

    sBbhBackgroundMusicStopped = FALSE;

    for (i = 0; i < SEQUENCE_PLAYERS; i++) {
        sequence_player_disable(&gSequencePlayers[i]);
    }
}

/**
 * Called from threads: thread5_game_loop
 */
void sound_banks_enable(UNUSED u8 player, u16 bankMask) {
    u8 i;

    for (i = 0; i < SOUND_BANK_COUNT; i++) {
        if (bankMask & 1) {
            sSoundBankDisabled[i] = FALSE;
        }
        bankMask = bankMask >> 1;
    }
}

UNUSED u32 unused_803209D8(u8 player, u8 channelIndex, u8 arg2) {
    if (gSequencePlayers[player].channels[channelIndex] != &gSequenceChannelNone) {
        gSequencePlayers[player].channels[channelIndex]->stopSomething2 = arg2;
        return arg2;
    }
    return 0;
}

/**
 * Set the moving speed for a sound bank, which may affect the volume and pitch
 * of the sound.
 *
 * Called from threads: thread5_game_loop
 */
void set_sound_moving_speed(u8 bank, u8 speed) {
    sSoundMovingSpeed[bank] = speed;
}

/**
 * Called from threads: thread5_game_loop
 */
void play_dialog_sound(u16 dialogID) {
    u8 speaker;

    if (dialogID >= DIALOG_COUNT) {
        dialogID = 0;
    }

    speaker = sDialogSpeaker[dialogID];
    if (speaker != 0xff) {
        play_sound(sDialogSpeakerVoice[speaker], gGlobalSoundSource);

        // Play music during bowser message that appears when first entering the
        // castle or when trying to enter a door without enough stars
        if (speaker == BOWS1) {
            seq_player_play_sequence(SEQ_PLAYER_ENV, SEQ_EVENT_KOOPA_MESSAGE, 0);
        }
    }

    // "You've stepped on the (Wing|Metal|Vanish) Cap Switch"
    if (dialogID == DIALOG_010 || dialogID == DIALOG_011 || dialogID == DIALOG_012) {
        play_puzzle_jingle();
    }
}

/**
 * Called from threads: thread5_game_loop
 */
void play_music(u8 player, u16 seqArgs, u16 fadeTimer) {
    u8 seqId = seqArgs & 0xff;
    u8 priority = seqArgs >> 8;
    u8 i;
    u8 foundIndex = 0;

    // Except for the background music player, we don't support queued
    // sequences. Just play them immediately, stopping any old sequence.
    if (player != SEQ_PLAYER_LEVEL) {
        seq_player_play_sequence(player, seqId, fadeTimer);
        return;
    }

    // Abort if the queue is already full.
    if (sBackgroundMusicQueueSize >= MAX_BACKGROUND_MUSIC_QUEUE_SIZE) {
        append_puppyprint_log("Sequence queue full, aborting.");
        return;
    }

    // If already in the queue, abort, after first restarting the sequence if
    // it is first, and handling disabled music somehow.
    // (That handling probably ought to occur even when the queue is full...)
    for (i = 0; i < sBackgroundMusicQueueSize; i++) {
        if (sBackgroundMusicQueue[i].seqId == seqId) {
            if (i == 0) {
#ifndef PERSISTENT_CAP_MUSIC
                seq_player_play_sequence(SEQ_PLAYER_LEVEL, seqId, fadeTimer);
#endif
            } else if (!gSequencePlayers[SEQ_PLAYER_LEVEL].enabled && !sBbhBackgroundMusicStopped) {
                stop_background_music(sBackgroundMusicQueue[0].seqId);
            }
            return;
        }
    }

    // Find the next sequence slot by priority.
    for (i = 0; i < sBackgroundMusicQueueSize; i++) {
        if (sBackgroundMusicQueue[i].priority <= priority) {
            foundIndex = i;
            i = sBackgroundMusicQueueSize; // break
        }
    }

    // If the sequence ends up first in the queue, start it, and make space for
    // one more entry in the queue.
    if (foundIndex == 0) {
        seq_player_play_sequence(SEQ_PLAYER_LEVEL, seqId, fadeTimer);
        sBackgroundMusicQueueSize++;
    }

    // Move all items up in queue, throwing away the last one if we didn't put
    // the new sequence first.
    for (i = sBackgroundMusicQueueSize - 1; i > foundIndex; i--) {
        sBackgroundMusicQueue[i].priority = sBackgroundMusicQueue[i - 1].priority;
        sBackgroundMusicQueue[i].seqId = sBackgroundMusicQueue[i - 1].seqId;
    }

    // Insert item into queue.
    sBackgroundMusicQueue[foundIndex].priority = priority;
    sBackgroundMusicQueue[foundIndex].seqId = seqId;
}

/**
 * Called from threads: thread5_game_loop
 */
void stop_background_music(u16 seqId) {
    if (sBackgroundMusicQueueSize == 0) {
        return;
    }

    // If sequence is not found, remove an empty queue item (the next empty
    // queue slot).
    u8 foundIndex = sBackgroundMusicQueueSize;
    u8 i;
    // Search for the sequence.
    for (i = 0; i < sBackgroundMusicQueueSize; i++) {
        if (sBackgroundMusicQueue[i].seqId == (u8) (seqId & SEQUENCE_NONE)) {
            // Remove sequence from queue. If it was first, play the next one,
            // or fade out the music.
            sBackgroundMusicQueueSize--;
            if (i == 0) {
                if (sBackgroundMusicQueueSize != 0) {
                    seq_player_play_sequence(SEQ_PLAYER_LEVEL, sBackgroundMusicQueue[1].seqId, 0);
                } else {
                    seq_player_fade_out(SEQ_PLAYER_LEVEL, 20);
                }
            }
            foundIndex = i;
            i = sBackgroundMusicQueueSize; // "break;"
        }
    }

    // Move later slots down.
    for (i = foundIndex; i < sBackgroundMusicQueueSize; i++) {
        sBackgroundMusicQueue[i].priority = sBackgroundMusicQueue[i + 1].priority;
        sBackgroundMusicQueue[i].seqId = sBackgroundMusicQueue[i + 1].seqId;
    }

    // @bug? If the sequence queue is full and we attempt to stop a sequence
    // that isn't in the queue, this writes out of bounds. Can that happen?
    sBackgroundMusicQueue[i].priority = 0;
}

/**
 * Called from threads: thread5_game_loop
 */
void fadeout_background_music(u16 seqId, u16 fadeOut) {
    if (sBackgroundMusicQueueSize != 0
        && sBackgroundMusicQueue[0].seqId == (u8) (seqId & SEQUENCE_NONE)) {
        seq_player_fade_out(SEQ_PLAYER_LEVEL, fadeOut);
    }
}

/**
 * Called from threads: thread5_game_loop
 */
void drop_queued_background_music(void) {
    if (sBackgroundMusicQueueSize != 0) {
        sBackgroundMusicQueueSize = 1;
    }
}

/**
 * Called from threads: thread5_game_loop
 */
u32 get_current_background_music(void) {
    if (sBackgroundMusicQueueSize != 0) {
        return (sBackgroundMusicQueue[0].priority << 8) + sBackgroundMusicQueue[0].seqId;
    }
    return -1;
}

/**
 * Called from threads: thread4_sound, thread5_game_loop (EU only)
 */
void func_80320ED8(void) {
#if defined(VERSION_EU) || defined(VERSION_SH)
    if (D_EU_80300558 != 0) {
        D_EU_80300558--;
    }

    if (gSequencePlayers[SEQ_PLAYER_ENV].enabled
        || sBackgroundMusicMaxTargetVolume == TARGET_VOLUME_UNSET || D_EU_80300558 != 0) {
#else
    if (gSequencePlayers[SEQ_PLAYER_ENV].enabled
        || sBackgroundMusicMaxTargetVolume == TARGET_VOLUME_UNSET) {
#endif
        return;
    }

    sBackgroundMusicMaxTargetVolume = TARGET_VOLUME_UNSET;
    begin_background_music_fade(50);

    if (sBackgroundMusicTargetVolume != TARGET_VOLUME_UNSET
        && (D_80332120 == SEQ_EVENT_MERRY_GO_ROUND || D_80332120 == SEQ_EVENT_PIRANHA_PLANT)) {
        seq_player_play_sequence(SEQ_PLAYER_ENV, D_80332120, 1);
        if (D_80332124 != 0xff) {
            seq_player_fade_to_target_volume(SEQ_PLAYER_ENV, 1, D_80332124);
        }
    }
}

/**
 * Called from threads: thread5_game_loop
 */
void play_secondary_music(u8 seqId, u8 bgMusicVolume, u8 volume, u16 fadeTimer) {
    if ((sCurrentBackgroundMusicSeqId == SEQUENCE_NONE)
        || (sCurrentBackgroundMusicSeqId == SEQ_MENU_TITLE_SCREEN)) {
        return;
    }

    if (sBackgroundMusicTargetVolume == TARGET_VOLUME_UNSET) {
        D_80332120 = seqId;
        sBackgroundMusicTargetVolume = bgMusicVolume + TARGET_VOLUME_IS_PRESENT_FLAG;
        begin_background_music_fade(fadeTimer);
        seq_player_play_sequence(SEQ_PLAYER_ENV, seqId, fadeTimer >> 1);
        if (volume < 0x80) {
            seq_player_fade_to_target_volume(SEQ_PLAYER_ENV, fadeTimer, volume);
        }
        D_80332124 = volume;
    } else if (volume != 0xff) {
        D_80332120 = seqId;
        sBackgroundMusicTargetVolume = bgMusicVolume + TARGET_VOLUME_IS_PRESENT_FLAG;
        begin_background_music_fade(fadeTimer);
        seq_player_fade_to_target_volume(SEQ_PLAYER_ENV, fadeTimer, volume);
        D_80332124 = volume;
    }
}

/**
 * Called from threads: thread5_game_loop
 * Plays the primary music and stops playing the secondary music. Call it to cancel the above function.
 */
void stop_secondary_music(u16 fadeTimer) {
    if (sBackgroundMusicTargetVolume != TARGET_VOLUME_UNSET) {
        sBackgroundMusicTargetVolume = TARGET_VOLUME_UNSET;
        D_80332120 = 0;
        D_80332124 = 0;
        begin_background_music_fade(fadeTimer);
        seq_player_fade_out(SEQ_PLAYER_ENV, fadeTimer);
    }
}

/**
 * Called from threads: thread3_main, thread5_game_loop
 */
void func_803210D4(u16 fadeDuration) {
    u8 i;

    if (sHasStartedFadeOut) {
        return;
    }

    if (gSequencePlayers[SEQ_PLAYER_LEVEL].enabled == TRUE) {
#if defined(VERSION_EU) || defined(VERSION_SH)
        func_802ad74c(0x83000000, fadeDuration);
#else
        seq_player_fade_to_zero_volume(SEQ_PLAYER_LEVEL, fadeDuration);
#endif
    }

    if (gSequencePlayers[SEQ_PLAYER_ENV].enabled == TRUE) {
#if defined(VERSION_EU) || defined(VERSION_SH)
        func_802ad74c(0x83010000, fadeDuration);
#else
        seq_player_fade_to_zero_volume(SEQ_PLAYER_ENV, fadeDuration);
#endif
    }

    for (i = 0; i < SOUND_BANK_COUNT; i++) {
        // Pickup and reward jingles, like menu sounds, finish across level fades.
        if (i != SOUND_BANK_MENU && i != SOUND_BANK_COINS && i != SOUND_BANK_REWARDS) {
            fade_channel_volume_scale(SEQ_PLAYER_SFX, i, 0, fadeDuration / 16);
        }
    }

    sHasStartedFadeOut = TRUE;
}

/**
 * Called from threads: thread5_game_loop
 */
void play_course_clear(s32 isKey) {
    if (isKey) {
        seq_player_play_sequence(SEQ_PLAYER_ENV, SEQ_EVENT_CUTSCENE_COLLECT_KEY, 0);
    } else {
        seq_player_play_sequence(SEQ_PLAYER_ENV, SEQ_EVENT_CUTSCENE_COLLECT_STAR, 0);
    }
    sBackgroundMusicMaxTargetVolume = TARGET_VOLUME_IS_PRESENT_FLAG | 0;
#if defined(VERSION_EU) || defined(VERSION_SH)
    D_EU_80300558 = 2;
#endif
    begin_background_music_fade(50);
}

/**
 * Called from threads: thread5_game_loop
 */
void play_peachs_jingle(void) {
    seq_player_play_sequence(SEQ_PLAYER_ENV, SEQ_EVENT_PEACH_MESSAGE, 0);
    sBackgroundMusicMaxTargetVolume = TARGET_VOLUME_IS_PRESENT_FLAG | 0;
#if defined(VERSION_EU) || defined(VERSION_SH)
    D_EU_80300558 = 2;
#endif
    begin_background_music_fade(50);
}

/**
 * Plays the puzzle jingle. Plays the dadada dadada *dadada* jingle
 * that usually plays when you solve a "puzzle", like chests, talking to
 * yoshi, releasing chain chomp, opening the pyramid top, etc.
 *
 * Called from threads: thread5_game_loop
 */
void play_puzzle_jingle(void) {
    seq_player_play_sequence(SEQ_PLAYER_ENV, SEQ_EVENT_SOLVE_PUZZLE, 0);
    sBackgroundMusicMaxTargetVolume = TARGET_VOLUME_IS_PRESENT_FLAG | 20;
#if defined(VERSION_EU) || defined(VERSION_SH)
    D_EU_80300558 = 2;
#endif
    begin_background_music_fade(50);
}

/**
 * Called from threads: thread5_game_loop
 */
void play_star_fanfare(void) {
    seq_player_play_sequence(SEQ_PLAYER_ENV, SEQ_EVENT_HIGH_SCORE, 0);
    sBackgroundMusicMaxTargetVolume = TARGET_VOLUME_IS_PRESENT_FLAG | 20;
#if defined(VERSION_EU) || defined(VERSION_SH)
    D_EU_80300558 = 2;
#endif
    begin_background_music_fade(50);
}

/**
 * Called from threads: thread5_game_loop
 */
void play_power_star_jingle(void) {
    seq_player_play_sequence(SEQ_PLAYER_ENV, SEQ_EVENT_CUTSCENE_STAR_SPAWN, 0);
    sBackgroundMusicMaxTargetVolume = TARGET_VOLUME_IS_PRESENT_FLAG | 20;
#if defined(VERSION_EU) || defined(VERSION_SH)
    D_EU_80300558 = 2;
#endif
    begin_background_music_fade(50);
}

/**
 * Called from threads: thread5_game_loop
 */
void play_race_fanfare(void) {
    seq_player_play_sequence(SEQ_PLAYER_ENV, SEQ_EVENT_RACE, 0);
    sBackgroundMusicMaxTargetVolume = TARGET_VOLUME_IS_PRESENT_FLAG | 20;
#if defined(VERSION_EU) || defined(VERSION_SH)
    D_EU_80300558 = 2;
#endif
    begin_background_music_fade(50);
}

/**
 * Called from threads: thread5_game_loop
 */
void play_toads_jingle(void) {
    seq_player_play_sequence(SEQ_PLAYER_ENV, SEQ_EVENT_TOAD_MESSAGE, 0);
    sBackgroundMusicMaxTargetVolume = TARGET_VOLUME_IS_PRESENT_FLAG | 20;
#if defined(VERSION_EU) || defined(VERSION_SH)
    D_EU_80300558 = 2;
#endif
    begin_background_music_fade(50);
}

/**
 * Called from threads: thread5_game_loop
 */
void sound_reset(u8 reverbPresetId) {
#if defined(VERSION_EU) || defined(VERSION_SH)
    const u32 presetCount = ARRAY_COUNT(sReverbSettings);
#else
    const u32 presetCount = ARRAY_COUNT(gReverbSettings);
#endif
    if (reverbPresetId >= presetCount) {
        reverbPresetId = 0;
    }
#if defined(VERSION_JP) || defined(VERSION_US)
    s32 loadLock = gAudioLoadLock;
    gAudioLoadLock = AUDIO_LOCK_LOADING;
    audio_wait_for_frame_tasks();
#endif
    sGameLoopTicked = 0;
    disable_all_sequence_players();
    sound_init();
#ifdef VERSION_SH
    func_802ad74c(0xF2000000, 0);
#endif
#if defined(VERSION_JP) || defined(VERSION_US)
    audio_reset_session(reverbPresetId);
#else
    audio_reset_session_eu(reverbPresetId);
#endif
    osWritebackDCacheAll();
    if (reverbPresetId != 7) {
        preload_sequence(SEQ_EVENT_SOLVE_PUZZLE, PRELOAD_BANKS | PRELOAD_SEQUENCE);
        preload_sequence(SEQ_EVENT_PEACH_MESSAGE, PRELOAD_BANKS | PRELOAD_SEQUENCE);
        preload_sequence(SEQ_EVENT_CUTSCENE_STAR_SPAWN, PRELOAD_BANKS | PRELOAD_SEQUENCE);
    }
    seq_player_play_sequence(SEQ_PLAYER_SFX, SEQ_SOUND_PLAYER, 0);
    sHasStartedFadeOut = FALSE;
#if defined(VERSION_JP) || defined(VERSION_US)
    gAudioLoadLock = loadLock;
#endif
}
