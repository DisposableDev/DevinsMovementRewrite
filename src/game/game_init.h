#ifndef GAME_INIT_H
#define GAME_INIT_H

#include <PR/ultratypes.h>
#include <PR/gbi.h>
#include <PR/os_cont.h>
#include <PR/os_message.h>

#include "types.h"
#include "memory.h"
#include "config.h"
#include "emutest.h"
#include "buffers/framebuffers.h"

// resetPending must be non-NULL. Success completes the read; -1 leaves no transfer,
// while CRASH_CONTROLLER_DMA_PENDING retains SI and outer rumble ownership.
#define CRASH_CONTROLLER_DMA_PENDING (-2)
s32 osContReadDataExForCrash(OSMesgQueue *mq, s32 (*resetPending)(void));
// Success starts a status read; wait on mq before decoding with osContGetQuery.
s32 osContStartQueryEx(OSMesgQueue *mq);
// TRUE releases outer rumble ownership; FALSE retains it for unfinished motor DMA.
s32 osMotorStopExForReset(OSPfs *pfs);

// Seed once on the first non-demo file selection after boot.
void game_start_rng_session(void);

#define PAUSE_BLEND_FRAMES 3
#define KEYBOARD_STICK_DEADZONE 6
#define KEYBOARD_STICK_FULL_INPUT 70

#define MARIO_ANIMS_POOL_SIZE 0x4000
#define DEMO_INPUTS_POOL_SIZE 0x800

// Emulators that the Instant Input patch should be applied to
#define INSTANT_INPUT_WHITELIST (EMU_PARALLEL_LAUNCHER | EMU_PROJECT64 | EMU_MUPEN)

struct GfxPool {
    Gfx buffer[GFX_POOL_SIZE];
    struct SPTask spTask;
};

struct DemoInput {
    u8 timer; // time until next input. if this value is 0, it means the demo is over
    s8 rawStickX;
    s8 rawStickY;
    u8 buttonMask;
};

enum ZBmodes {
    KEEP_ZBUFFER = 0,
    CLEAR_ZBUFFER = 1,
};

extern struct Controller gControllers[MAXCONTROLLERS];
extern OSContStatus gControllerStatuses[MAXCONTROLLERS];
extern OSContPadEx gControllerPads[MAXCONTROLLERS];
extern OSMesgQueue gGameVblankQueue;
extern OSMesgQueue gGfxVblankQueue;
extern OSMesg gGameMesgBuf[1];
extern OSMesg gGfxMesgBuf[1];
extern struct VblankHandler gGameVblankHandler;
extern uintptr_t gPhysicalFramebuffers[FRAMEBUFFER_COUNT];
extern uintptr_t gPhysicalZBuffer;
extern void *gMarioAnimsMemAlloc;
extern void *gDemoInputsMemAlloc;
extern struct SPTask *gGfxSPTask;
extern Gfx *gDisplayListHead;
extern u8 *gGfxPoolEnd;
extern struct GfxPool *gGfxPool;

// Keep room for the full sync and end commands while the frame is built.
#define MASTER_END_COMMANDS 2

static inline s32 gfx_pool_has_commands(const Gfx *head, s32 commands) {
    return gGfxPoolEnd - (const u8 *) head >= commands * (s32) sizeof(Gfx);
}

extern u8 gControllerBits;
extern u8 gBorderHeight;
#ifdef VANILLA_STYLE_CUSTOM_DEBUG
extern u8 gCustomDebugMode;
#endif
#ifdef SRAM
extern s8 gSramProbe;
#endif

extern void (*gGoddardVblankCallback)(void);
extern struct Controller *const gPlayer1Controller;
extern struct Controller *const gPlayer2Controller;
extern struct Controller *const gPlayer3Controller;
extern struct Controller *const gPlayer4Controller;
void adjust_analog_stick(struct Controller *controller);
// Full input is a raw axial value strictly above the deadzone.
void adjust_analog_stick_range(struct Controller *controller, s32 deadzone, s32 fullInput);
extern struct DemoInput *gCurrDemoInput;
extern u16 gDemoInputListID;
extern struct DemoInput gRecordedDemoInput;

// this area is the demo input + the header. when the demo is loaded in, there is a header the size
// of a single word next to the input list. this word is the current ID count.
extern struct DmaHandlerList gMarioAnimsBuf;
extern struct DmaHandlerList gDemoInputsBuf;

extern u8 gMarioAnims[];
extern u8 gDemoInputs[];

extern u16 sRenderingFramebuffer;
extern u8 gFrameGammaDither[FRAMEBUFFER_COUNT];
void game_present_completed_frame(u16 framebuffer);
extern u32 gGlobalTimer;

#if JRB_PERF_TRIALS
#define JRB_TRACE_LENGTH 512

struct JrbTraceRecord {
    u32 clock;
    u32 frame;
    u32 vi;
    u32 detail;
};

enum JrbTraceEvent {
    JRB_TRACE_EVENT_START,
    JRB_TRACE_EVENT_WAIT,
    JRB_TRACE_EVENT_SUBMIT,
    JRB_TRACE_EVENT_END,
    JRB_TRACE_EVENT_RETRACE,
    JRB_TRACE_EVENT_DONE,
    JRB_TRACE_EVENT_AUDIO_START,
    JRB_TRACE_EVENT_AUDIO_END,
    JRB_TRACE_EVENT_COUNT,
};

extern volatile u32 gJrbDeadlineTrace;
extern volatile u32 gJrbTraceIndices[JRB_TRACE_EVENT_COUNT];
extern struct JrbTraceRecord gJrbTraceStart[JRB_TRACE_LENGTH];
extern struct JrbTraceRecord gJrbTraceWait[JRB_TRACE_LENGTH];
extern struct JrbTraceRecord gJrbTraceSubmit[JRB_TRACE_LENGTH];
extern struct JrbTraceRecord gJrbTraceEnd[JRB_TRACE_LENGTH];
extern struct JrbTraceRecord gJrbTraceRetrace[JRB_TRACE_LENGTH];
extern struct JrbTraceRecord gJrbTraceDone[JRB_TRACE_LENGTH];
extern struct JrbTraceRecord gJrbTraceAudioStart[JRB_TRACE_LENGTH];
extern struct JrbTraceRecord gJrbTraceAudioEnd[JRB_TRACE_LENGTH];
extern u32 gNumVblanks;

void jrb_perf_trace(enum JrbTraceEvent event, struct JrbTraceRecord *ring, u32 detail);
#define JRB_TRACE(event, ring, detail) jrb_perf_trace((event), (ring), (u32) (detail))
#else
#define JRB_TRACE(event, ring, detail) ((void) 0)
#endif

void setup_game_memory(void);
// Read the deadline without restarting the effects timing sample. When there is no
// deadline, return 0x7fffffff and leave the sample untouched.
s32 frame_retrace_ticks_remaining(u32 *sample);
// Start a render interval sample. TRUE if time to the target retrace is below
// the estimated cost, with reserveTicks as the minimum in CPU counter ticks.
s32 frame_retrace_budget_low(s32 reserveTicks);
void thread5_game_loop(UNUSED void *arg);
void clear_framebuffer(s32 color);
void clear_viewport(Vp *viewport, s32 color);
void make_viewport_clip_rect(Vp *viewport);
void init_rcp(s32 resetZB);
// Call before scene drawing and after all HUD/menu/debug drawing, respectively.
s32 pause_screen_blend_active(void);
void prepare_pause_screen_blend(s32 normalViewport);
void render_pause_screen_blend(void);
void render_pause_world_native(s32 normalViewport);
void game_render_set_area_ready(s32 ready);
void prepare_debug_overlay(void);
void end_master_display_list(void);
void render_init(void);
void select_gfx_pool(void);
void wait_for_graphics_task(void);
u32 sample_startup_framebuffer(void);
void display_and_vsync(void);

#endif // GAME_INIT_H
