#ifndef TYPES_H
#define TYPES_H

// This file contains various data types used in Super Mario 64 that don't yet
// have an appropriate header.

#include <ultra64.h>
#include "macros.h"
#include "config.h"

#define BIT(i) (1 << (i))
#define BITMASK(size) ((BIT(size)) - 1)
#define SHIFTED_BITMASK(size, shift) (BITMASK(size) << shift)

#define COND_BIT(cond, dst, flag)                                                                      \
    {                                                                                                  \
        if ((cond)) {                                                                                  \
            (dst) |= (flag);                                                                           \
        } else {                                                                                       \
            (dst) &= ~(flag);                                                                          \
        }                                                                                              \
    }

#define SCREEN_CENTER_X (SCREEN_WIDTH / 2)
#define SCREEN_CENTER_Y (SCREEN_HEIGHT / 2)

struct Config {
    f32 audioFrequency;
#ifdef WIDE
    s16 widescreen;
#endif
    u8 tvType;
};

typedef struct Controller {
    /*0x00*/ s16 rawStickX;  // Analog stick [-128, 128] positive is right. Used for menus.
    /*0x02*/ s16 rawStickY;  // Analog stick [-128, 128] positive is up. Used for menus.
    /*0x04*/ f32 stickX;     // Analog stick [-64, 64] positive is right. Used for gameplay.
    /*0x08*/ f32 stickY;     // Analog stick [-64, 64] positive is up. Used for gameplay.
    /*0x0C*/ f32 stickMag;   // Analog stick distance from center [0, 64]. Used for gameplay.
    /*0x10*/ u16 buttonDown; // Buttons held down on the current frame.
    /*0x12*/ u16
        buttonPressed; // Buttons pressed on the current frame but not held on the previous frame.
    /*0x14*/ u16
        buttonReleased; // Burrons released on the current frame and held on the previous frame.
    /*0x18*/ OSContStatus *statusData; // Pointer to the controller status data in gControllerStatuses.
    /*0x1C*/ OSContPadEx *controllerData; // Pointer to the raw input data in gControllerPads.
    /*0x20*/ s32 port;                    // The port index this controller is plugged into [0, 3].
} Controller;                             /*0x24*/

// -- Booleans --

typedef u8 Bool8;
typedef u16 Bool16;
typedef u32 Bool32;

// -- Vectors --

typedef u8 Vec2uc[2];
typedef s8 Vec2c[2];
typedef s16 Vec2s[2];
typedef s32 Vec2i[2];
typedef f32 Vec2f[2];
typedef f64 Vec2d[2];

typedef u8 Vec3uc[3];
typedef s8 Vec3c[3];
typedef s16 Vec3s[3];
typedef s32 Vec3i[3];
typedef f32 Vec3f[3]; // X, Y, Z, where Y is up
typedef f64 Vec3d[3];

typedef u8 Vec4uc[4];
typedef s8 Vec4c[4];
typedef s16 Vec4s[4];
typedef s32 Vec4i[4];
typedef f32 Vec4f[4];
typedef f64 Vec4d[4];

typedef f32 Mat2[2][2];
typedef f32 Mat3[3][3];
typedef f32 Mat4[4][4];

// -- Scripts --
typedef uintptr_t GeoLayout;
typedef uintptr_t LevelScript;
typedef uintptr_t BehaviorScript;

// -- Mario/Objects --
typedef s32 MarioAction;
typedef s32 MarioActionArg;
typedef u32 MarioInteraction;
typedef u32 InteractType;
typedef u32 MarioStep;

typedef void (*ObjActionFunc)(void);

typedef s8 ObjAction8;
typedef s32 ObjAction32;
typedef s16 ColFlags;

// -- Collision --
typedef ROOM_DATA_TYPE RoomData;
typedef COLLISION_DATA_TYPE Collision; // Collision is by default an s16, but it's best to have it match
                                       // the type of COLLISION_DATA_TYPE
typedef Collision TerrainData;
typedef Collision Vec3t[3];
typedef Collision SurfaceType;

// -- Colors/Textures --

// 0.0f to 1.0f
typedef f32 ColorF;
typedef ColorF AlphaF;
typedef ColorF ColorRGBf[3];
typedef ColorF ColorRGBAf[4];
typedef ColorF ColorHSVf[3];
typedef ColorF ColorHSVAf[4];

// 0 to 255
typedef u8 Color;
typedef Color Alpha;
typedef Color ColorRGB[3];
typedef Color ColorRGBA[4];
typedef Color ColorHSV[3];
typedef Color ColorHSVA[4];

// Formats:
typedef u32 CompositeColor; // to be casted to one of the following:
typedef u8 I4;              // u4
typedef u8 I8;
typedef u8 IA4; // u4, components u3 & u1
typedef u8 IA8;
typedef u8 IA16Component;
typedef u16 IA16;
typedef u8 RGBA16Component; // components u5 & u1
typedef u16 RGBA16;
typedef u32 RGBA16Return32;
typedef u32 RGBA16FILL; // RGBA16 but twice, Used for gDPSetFillColor
typedef u8 RGBA32Component;
typedef u32 RGBA32;
typedef u8 CI4; // u4
typedef u8 CI8;
typedef Color Texture;
typedef u32 Texture32;

typedef s16 TextureCoord;

// -- Models --

typedef u8 ModelID8;
typedef u16 ModelID16;
typedef u32 ModelID32;

// -- Animations --
typedef s16 AnimValue;
typedef u16 AnimIndex;
typedef s16 AnimID16;
typedef s32 AnimID32;
typedef s16 AnimFrame16;
typedef s32 AnimFrame32;
typedef s32 AnimAccel;

// -- Misc. Data --

typedef s16 DialogID16;
typedef s32 DialogID;
typedef s32 DrawingLayer;
typedef s16 PaintingData;
typedef s32 CameraTransitionAngle;
typedef s16 Movtex;
typedef s16 MacroObject;
typedef s16 Trajectory;
typedef u8 CutsceneID;

typedef u8 uchar;

enum SpTaskState {
    SPTASK_STATE_NOT_STARTED,
    SPTASK_STATE_RUNNING,
    SPTASK_STATE_INTERRUPTED,
    SPTASK_STATE_FINISHED,
    SPTASK_STATE_FINISHED_DP
};

struct SPTask {
    /*0x00*/ OSTask task;
    /*0x40*/ OSMesgQueue *msgqueue;
    /*0x44*/ OSMesg msg;
    /*0x48*/ enum SpTaskState state;
    /*0x4C*/ u16 framebuffer;
    /*0x4E*/ u16 presentOnComplete;
}; // size = 0x50, align = 0x8

struct VblankHandler {
    OSMesgQueue *queue;
    OSMesg msg;
};

enum AnimFlags {
    ANIM_FLAG_NOLOOP = BIT(0),     // 0x01
    ANIM_FLAG_FORWARD = BIT(1),    // 0x02
    ANIM_FLAG_NO_ACCEL = BIT(2),   // 0x04
    ANIM_FLAG_HOR_TRANS = BIT(3),  // 0x08
    ANIM_FLAG_VERT_TRANS = BIT(4), // 0x10
    ANIM_FLAG_DISABLED = BIT(5),   // 0x20
    ANIM_FLAG_NO_TRANS = BIT(6),   // 0x40
    ANIM_FLAG_UNUSED = BIT(7),     // 0x80
};

struct Animation {
    /*0x00*/ s16 flags;
    /*0x02*/ s16 animYTransDivisor;
    /*0x04*/ s16 startFrame;
    /*0x06*/ s16 loopStart;
    /*0x08*/ s16 loopEnd;
    /*0x0A*/ s16 unusedBoneCount;
    /*0x0C*/ const s16 *values;
    /*0x10*/ const u16 *index;
    /*0x14*/ u32 length; // only used with Mario animations to determine how much to load. 0 otherwise.
};

#define ANIMINDEX_NUMPARTS(animindex) (sizeof(animindex) / sizeof(u16) / 6 - 1)

struct GraphNode {
    /*0x00*/ s16 type;  // structure type
    /*0x02*/ s16 flags; // hi = drawing layer, lo = rendering modes
    /*0x04*/ struct GraphNode *prev;
    /*0x08*/ struct GraphNode *next;
    /*0x0C*/ struct GraphNode *parent;
    /*0x10*/ struct GraphNode *children;
};

struct AnimInfo {
    /*0x00 0x38*/ s16 animID;
    /*0x02 0x3A*/ s16 animYTrans;
    /*0x04 0x3C*/ struct Animation *curAnim;
    /*0x08 0x40*/ s16 animFrame;
    /*0x0A 0x42*/ u16 animTimer;
    /*0x0C 0x44*/ s32 animFrameAccelAssist;
    /*0x10 0x48*/ s32 animAccel;
};

struct GraphNodeObject {
    /*0x00*/ struct GraphNode node;
    /*0x14*/ struct GraphNode *sharedChild;
    /*0x18*/ s8 areaIndex;
    /*0x19*/ s8 activeAreaIndex;
    /*0x1A*/ Vec3s angle;
    /*0x20*/ Vec3f pos;
    /*0x2C*/ Vec3f scale;
    /*0x38*/ struct AnimInfo animInfo;
    /*0x4C*/ struct SpawnInfo *spawnInfo;
    /*0x50*/ Mat4 *throwMatrix; // matrix ptr
    /*0x54*/ Vec3f cameraToObject;
};

struct ObjectNode {
    struct GraphNodeObject gfx;
    struct ObjectNode *next;
    struct ObjectNode *prev;
};

// NOTE: Since ObjectNode is the first member of Object, it is difficult to determine
// whether some of these pointers point to ObjectNode or Object.
#define MAX_OBJECT_FIELDS 0x50

struct Object {
    /*0x000*/ struct ObjectNode header;
    /*0x068*/ struct Object *parentObj;
    /*0x06C*/ struct Object *prevObj;
    /*0x070*/ u32 collidedObjInteractTypes;
    /*0x074*/ s16 activeFlags;
    /*0x076*/ s16 numCollidedObjs;
    /*0x078*/ struct Object *collidedObjs[4];
    /*0x088*/
    union {
        // Object fields. See object_fields.h.
        u32 asU32[MAX_OBJECT_FIELDS];
        s32 asS32[MAX_OBJECT_FIELDS];
        s16 asS16[MAX_OBJECT_FIELDS][2];
        f32 asF32[MAX_OBJECT_FIELDS];
#if !IS_64_BIT
        s16 *asS16P[MAX_OBJECT_FIELDS];
        s32 *asS32P[MAX_OBJECT_FIELDS];
        struct Animation **asAnims[MAX_OBJECT_FIELDS];
        struct Waypoint *asWaypoint[MAX_OBJECT_FIELDS];
        struct ChainSegment *asChainSegment[MAX_OBJECT_FIELDS];
        struct Object *asObject[MAX_OBJECT_FIELDS];
        struct Surface *asSurface[MAX_OBJECT_FIELDS];
        void *asVoidPtr[MAX_OBJECT_FIELDS];
        const void *asConstVoidPtr[MAX_OBJECT_FIELDS];
#endif
    } rawData;
#if IS_64_BIT
    union {
        s16 *asS16P[MAX_OBJECT_FIELDS];
        s32 *asS32P[MAX_OBJECT_FIELDS];
        struct Animation **asAnims[MAX_OBJECT_FIELDS];
        struct Waypoint *asWaypoint[MAX_OBJECT_FIELDS];
        struct ChainSegment *asChainSegment[MAX_OBJECT_FIELDS];
        struct Object *asObject[MAX_OBJECT_FIELDS];
        struct Surface *asSurface[MAX_OBJECT_FIELDS];
        void *asVoidPtr[MAX_OBJECT_FIELDS];
        const void *asConstVoidPtr[MAX_OBJECT_FIELDS];
    } ptrData;
#endif
    /*0x1C8*/ u8 cameraDistanceCulled; // Per-object drawing history; independent of behavior distance.
    /*0x1C9*/ u8 coinGridValid;
    // Cell at the last pickup check, before this object's update.
    /*0x1CA*/ s8 coinGridX;
    /*0x1CB*/ s8 coinGridZ;
    /*0x1CC*/ const BehaviorScript *curBhvCommand;
    /*0x1D0*/ u32 bhvStackIndex;
    /*0x1D4*/ uintptr_t bhvStack[8];
    /*0x1F4*/ s16 bhvDelayTimer;
    /*0x1F6*/ s16 respawnInfoType;
    /*0x1F8*/ f32 hitboxRadius;
    /*0x1FC*/ f32 hitboxHeight;
    /*0x200*/ f32 hurtboxRadius;
    /*0x204*/ f32 hurtboxHeight;
    /*0x208*/ f32 hitboxDownOffset;
    /*0x20C*/ const BehaviorScript *behavior;
    /*0x210*/ u32 metalContactCooldown; // Passive Metal hits; paused with enemy updates.
    /*0x214*/ struct Object *platform;
    /*0x218*/ void *collisionData;
    /*0x21C*/ Mat4 transform;
    /*0x25C*/ void *respawnInfo;
    struct Object *bowserArenaOwner;
    u16 bowserArenaBooTimer;
    u16 bowserArenaSpinyAge;
    u16 bowserThrowAirFrames;
    u8 bowserArenaFade, bowserArenaCoinRolled;
    u8 bowserArenaStage, bowserArenaFireMask, bowserArenaCollapse;
    u8 bowserArenaFallAllowed;
    u8 enemyVisibilityFade;
    u8 appearanceFade;
    /*0x274*/ u32 metalContactPendingDefeat; // One committed passive hit, consumed before enemy AI.
};

struct ObjectHitbox {
    /*0x00*/ u32 interactType;
    /*0x04*/ u8 downOffset;
    /*0x05*/ s8 damageOrCoinValue;
    /*0x06*/ s8 health;
    /*0x07*/ s8 numLootCoins;
    /*0x08*/ s16 radius;
    /*0x0A*/ s16 height;
    /*0x0C*/ s16 hurtboxRadius;
    /*0x0E*/ s16 hurtboxHeight;
};

struct Waypoint {
    s16 flags;
    Vec3s pos;
};

struct Normal {
    /*0x00*/ f32 x;
    /*0x04*/ f32 y;
    /*0x08*/ f32 z;
};

struct Surface {
    /*0x00*/ TerrainData type;
    /*0x02*/ TerrainData force;
    /*0x04*/ s8 flags;
    /*0x05*/ RoomData room;
    /*0x06*/ s16 lowerY;
    /*0x08*/ s16 upperY;
    /*0x0A*/ Vec3t vertex1;
    /*0x10*/ Vec3t vertex2;
    /*0x16*/ Vec3t vertex3;
    /*0x1C*/ struct Normal normal;
    /*0x28*/ f32 originOffset;
    /*0x2C*/ struct Object *object;
};

#define PUNCH_STATE_TIMER_MASK 0b00111111
#define PUNCH_STATE_TYPES_MASK 0b11000000

enum PunchStateTypes {
    PUNCH_STATE_TYPE_FIRST_PUNCH = (0 << 6),
    PUNCH_STATE_TYPE_SECOND_PUNCH = (1 << 6),
    PUNCH_STATE_TYPE_KICK = (2 << 6),
};

struct MarioBodyState {
    /*0x00*/ u32 action;
    /*0x04*/ s8 capState; /// see MarioCapGSCId
    /*0x05*/ s8 eyeState;
    /*0x06*/ s8 handState;
    /*0x07*/ s8 wingFlutter; /// whether Mario's wing cap wings are fluttering
    /*0x08*/ s16 modelState;
    /*0x0A*/ s8 grabPos;
    /*0x0B*/ u8 punchState; /// 2 bits for type of punch, 6 bits for punch animation timer
    /*0x0C*/ Vec3s torsoAngle;
    /*0x12*/ Vec3s headAngle;
    /*0x18*/ Vec3f heldObjLastPosition; /// also known as HOLP
    u8 capBlinkBlend;                   // MarioCapBlinkState; one update at a warning edge.
    s8 capBlinkCapState;
    s8 capBlinkHandState;
    s16 capBlinkModelState; // Ordinary appearance underneath the power-up appearance.
};

struct MarioMovementProfile;

#define MARIO_HEALTH_MAX 8

struct MarioState {
    /*0x00*/ u16 playerID;
    /*0x02*/ u16 input;
    /*0x04*/ u32 flags;
    /*0x08*/ u32 particleFlags;
    /*0x0C*/ u32 action;
    /*0x10*/ u32 prevAction;
    /*0x14*/ u32 terrainSoundAddend;
    /*0x18*/ u16 actionState;
    /*0x1A*/ u16 actionTimer;
    /*0x1C*/ u32 actionArg;
    /*0x20*/ f32 intendedMag;
    /*0x24*/ s16 intendedYaw;
    /*0x26*/ s16 invincTimer;
    /*0x28*/ u8 framesSinceA;
    /*0x29*/ u8 framesSinceB;
    /*0x2A*/ u8 wallKickTimer;
    /*0x2B*/ u8 doubleJumpTimer;
    /*0x2C*/ Vec3s faceAngle;
    /*0x32*/ Vec3s angleVel;
    /*0x38*/ s16 slideYaw;
    /*0x3A*/ s16 twirlYaw;
    /*0x3C*/ Vec3f pos;
    /*0x48*/ Vec3f vel;
    /*0x54*/ f32 forwardVel;
    /*0x58*/ f32 slideVelX;
    /*0x5C*/ f32 slideVelZ;
    /*0x60*/ struct Surface *wall;
    /*0x64*/ struct Surface *ceil;
    /*0x68*/ struct Surface *floor;
    /*0x6C*/ f32 ceilHeight;
    /*0x70*/ f32 floorHeight;
    /*0x74*/ s16 floorYaw;
#define floorAngle floorYaw
    /*0x76*/ s16 waterLevel;
    /*0x78*/ struct Object *interactObj;
    /*0x7C*/ struct Object *heldObj;
    /*0x80*/ struct Object *usedObj;
    /*0x84*/ struct Object *riddenObj;
    /*0x88*/ struct Object *marioObj;
    /*0x8C*/ struct SpawnInfo *spawnInfo;
    /*0x90*/ struct Area *area;
    /*0x94*/ struct PlayerCameraState *statusForCamera;
    /*0x98*/ struct MarioBodyState *marioBodyState;
    /*0x9C*/ struct Controller *controller;
    /*0xA0*/ struct DmaHandlerList *animList;
    /*0xA4*/ u32 collidedObjInteractTypes;
    /*0xA8*/ s16 numCoins;
    /*0xAA*/ s16 numStars;
    /*0xAC*/ s8 numKeys; // Unused key mechanic
    /*0xAD*/ s8 numLives;
    /*0xAE*/ u8 health; // Whole power-meter wedges, from 0 to MARIO_HEALTH_MAX.
    /*0xB0*/ s16 animYTrans;
    /*0xB2*/ u8 hurtCounter; // Pending damage in update ticks.
    /*0xB3*/ u8 healCounter; // Pending healing in update ticks.
    /*0xB4*/ u8 squishTimer;
    /*0xB5*/ u8 fadeWarpOpacity;
    /*0xB6*/ u16 capTimer;
    /*0xB8*/ s16 prevNumStarsForDialog;
    /*0xBC*/ f32 peakHeight;
    /*0xC0*/ f32 quicksandDepth;
    /*0xC4*/ f32 windGravity;
    // -- HackerSM64 MarioState fields begin --
#ifdef BREATH_METER
    s16 breath;
    u8 breathCounter;
#endif
#ifdef PREVENT_DEATH_LOOP
    u8 isDead : 1;
#endif
    Vec3f lastSafePos;
    Vec3f capRecoverySpawn;
    Vec3f prevPos;
    f32 lateralSpeed;
    f32 moveSpeed;
    s16 movePitch;
    s16 moveYaw;
    s16 ceilYaw;
    s16 wallYaw;
    // -- HackerSM64 MarioState fields end --
    f32 slopeJumpKickImpactSpeed; // Pre-brake contact speed, retained only through freefall
                                  // landing.
    f32 wallKickStartForwardVel;  // Raw contact speed; kick minimum applies on launch.
    Vec3f wallKickContactNormal;  // Copied contact; dynamic surfaces are rebuilt each update.
    s16 wallKickContactYaw;
    u32 wallKickContactFrame;
    u32 capPickupLockStartFrame; // Gameplay frame on which the normal cap was lost.
    u32 forcedPausePressFrame;
    u8 wallKickChainCount;     // Wall kicks since last landing or nonair action.
    u8 wallKickFromDoubleJump; // Double-jump chain through wall contact, kick and landing.
    u32 airTwirlSourceAction;  // Preserve the source jump's gravity and short-hop rules.
    s16 airTwirlStartAngle;
    s16 airTwirlWallYaw;
    s16 airTwirlCooldown;
    u8 airTwirlCooldownResetByCoin;
    u8 airTwirlInputFrames; // Pending airborne L press, including cooldown.
    u8 airTwirlJumpQueued;  // Grounded A+L chord, consumed on the next update.
    u8 airTwirlLPressed;    // Eligible grounded L edge from the previous update.
    u8 airTwirlFlightRollFrame;
    u8 airTwirlUsed; // Replenished by coins, actual landing, water entry or initialization.
    u8 airTwirlWingResetUsed;
    u8 airTwirlGravity;
    u8 airTwirlContinue;
    u8 airTwirlWallContact;
    u8 airTwirlWallBounceCount; // Genuine rebounds within the current twirl cycle.
    u8 airTwirlWingControlTimer;
    u8 wallTwirlSoundTimer;
    f32 airTwirlWingSpeedLimit;
    u8 wallBonkMomentum; // Preserve reflected speed through non-damaging bonk recovery.
    u8 wallKickContactSoundPlayed;
    u8 rolloutWallKickFrames;      // Completed forward-rollout updates, capped after wall-kick
                                   // delay.
    u8 rolloutFrames;              // Completed rollout updates, capped after water-support delay.
    u8 slideKickStartupFrames;     // Startup updates, capped after wall-bonk protection expires.
    u8 backwardSlopeSlideCount;    // Fast backward slope-slide entries in this slide/jump chain,
                                   // capped at three.
    u8 backwardButtSlideJumpCount; // Backward butt-slide jumps in this chain, capped at three.
    u8 windCatchActive;            // Braking episode above a vertical-wind death boundary.
    u8 windColumnActive;           // Previous update's physical wind-column membership.
    u8 windDeathGraceTimer;        // Remaining updates of the entry-only death-plane grace.
    u8 zHeldFrames;                // Time held for ordinary standing/running crouch entry.
    u8 zCrouchBuffered;
    u8 zBPressed;           // B was pressed while Z was held, before Z takes input priority.
    u8 crouchSlideNeutral;  // Reserved; crouch-slide controls read current stick input.
    u8 crouchSlideFrames;   // Completed slide updates, capped at the long-jump window.
    u8 crouchSlideBackflip; // Backward+A queued during this slide's startup.
    u8 backwardLongJumpChain, backwardLongJumpCrouchFrames;
    u8 groundPoundBounceCooldown;
    u8 metalFallGroundPoundImpact; // Automatic impact without changing the landing action.
    u8 waterGroundPoundImpact;     // Floor hit visible to object updates and the next interaction
                                   // pass.
    u8 groundTakeoffThisFrame;     // Ordinary jump started during this input update.
    u8 objectRecoveryAFrames, objectRecoveryBFrames;
    u8 objectThrowInputFrames;
    u8 automaticAFrames, automaticBFrames, automaticZFrames;
    u8 groundPoundInputFrames;
    u8 landingJumpBufferedEdge; // Replayed A is consumed by the next takeoff.
    u8 landingJumpInputFrames;  // Fresh A before landing, retained for six updates.
    u16 forcedPauseButtons;
    s8 forcedPauseInputPort;
    u8 wallBlastHurtTicks;          // Pending damage ticks exempt from Least Combat.
    u8 forcedPauseHeldZ;            // Held modifier for a buffered A/B press, valid while queued.
    u8 wallKickInputFrames;         // Fresh airborne A up to two updates before wall contact.
    u8 wallKickForwardStickFrames;  // Strong forward stick on contact or in the prior three
                                    // updates.
    u8 wallKickBackwardStickFrames; // Same history for backflips and backward triple jumps.
    u8 burnCoinJumpPending;         // Remaining recent-held-A buffer on burning coin recovery.
    u8 yoshiCoinDeathPending;       // Gift coin made the queued damage fatal.
    u8 respawnHealCounter;          // Pending refill ticks excluded from restored-health statistics.
    u8 poisonMushroomDeathPending;  // Poison mushroom contact forces an ordinary Game Over.
    u8 capPickupLockFrames;         // Updates remaining before a lost normal cap can be recovered.
    u8 spawnFallProtection;         // Suppress fall damage until the first landing after level entry.
    u8 fastMetalFallSquish;         // Heavy Metal fall uses the normal squash frames at double speed.
    u8 bullyKnockbackActive;
    u16 bullyKnockbackBuffer;        // Shared A/B requests for all knockback recoveries.
    u8 bullyKnockbackImmunityFrames; // Bully-only grace after knockback recovery.
    u8 bowserKnockbackActive;        // Waits until control returns after a Bowser knockdown.
    u8 bowserRecoveryFrames;         // Uninterrupted post-recovery immunity countdown.
    u16 invincibilityContactFrames;  // Consecutive updates that hold the damage timer.
    u8 bowserPowerMeterFadeFrames;
    u8 heaveHoThrowPendingLanding;  // A real Heave-Ho throw is still airborne.
    u8 heaveHoThrowRecoveryPending; // Wait for the throw's landing recovery to end.
    u8 heaveHoLaunchImmunityFrames; // Heave-Ho-only grace after recovery.
    u16 soakedTimer;                // Dry gameplay updates remaining after water contact (150 = five
                                    // seconds).
    u8 soakedThisUpdate;      // Snapshot shared by hazards and particles, including dry update 150.
    u8 soakedWaterContact;    // Requires leaving water before a consumed status can refresh.
    u8 waterWalkCooldown;     // Eligible updates remaining before water support returns.
    u8 waterWalkDisabled;     // Deep-water entry requires dry or shallow footing to rearm.
    u8 waterWalkTwirl;        // Ground twirl entered from an already supported water floor.
    u8 soakedDripFrames;      // Gameplay updates since the last dry drip.
    u8 soakedFlameProtection; // Consumed Soaked still protects continuous flame contact.
    const struct MarioMovementProfile *movementProfile;
    struct Object *metalFallGroundPoundFloorObject; // Struck floor object.
    struct Object *waterGroundPoundFloorObject;     // Snapshot before dynamic surfaces are rebuilt.
    u32 forcedCapFlags;                             // Infinite caps owned by active cheat selections.
    u32 naturalCapFlags;   // Collected/scripted powers, independent of forced caps.
    Vec3f bowserImpactPos; // Landing/wave origin copied before the next Mario update.
};

#endif // TYPES_H
