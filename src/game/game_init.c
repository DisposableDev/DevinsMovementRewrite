#include <ultra64.h>

#include "sm64.h"
#include "mario_character.h"
#include "gfx_dimensions.h"
#include "audio/external.h"
#include "buffers/buffers.h"
#include "buffers/gfx_output_buffer.h"
#include "buffers/framebuffers.h"
#include "buffers/zbuffer.h"
#include "debugger/assert.h"
#include "engine/level_script.h"
#include "engine/math_util.h"
#include "game_init.h"
#include "boot_prompt.h"
#include "game_options.h"
#include "game_options_menu.h"
#include "game_options_runtime.h"
#include "game_options_input.h"
#include "ingame_menu.h"
#include "dialog_ids.h"
#include "object_list_processor.h"
#include "level_table.h"
#include "main.h"
#include "memory.h"
#include "save_file.h"
#include "seq_ids.h"
#include "sound_init.h"
#include "print.h"
#include "segment2.h"
#include "segment_symbols.h"
#include "rumble_init.h"
#ifdef SRAM
#include "sram.h"
#endif
#include "puppyprint.h"
#ifdef REONUCAM
#include "camera.h"
#endif
#include "debug_box.h"
#include "profiling.h"
#include "debug.h"
#include "emutest.h"
#include "area.h"
#include "level_update.h"
#include "gcc_profile.h"
#include "input_display.h"

// Gfx handlers
struct SPTask *gGfxSPTask;
Gfx *gDisplayListHead;
u8 *gGfxPoolEnd;
struct GfxPool *gGfxPool;

// OS Controllers
struct Controller gControllers[MAXCONTROLLERS];
OSContStatus gControllerStatuses[MAXCONTROLLERS];
OSContPadEx gControllerPads[MAXCONTROLLERS];
u8 gControllerBits = 0b0000;
u8 gBorderHeight;
#ifdef VANILLA_STYLE_CUSTOM_DEBUG
u8 gCustomDebugMode;
#endif
#ifdef SRAM
s8 gSramProbe;
#endif
OSMesgQueue gGameVblankQueue;
OSMesgQueue gGfxVblankQueue;
OSMesg gGameMesgBuf[1];
OSMesg gGfxMesgBuf[1];

// Vblank Handler
struct VblankHandler gGameVblankHandler;

// Buffers
uintptr_t gPhysicalFramebuffers[FRAMEBUFFER_COUNT];
uintptr_t gPhysicalZBuffer;

// Mario Anims and Demo allocation
void *gMarioAnimsMemAlloc;
void *gDemoInputsMemAlloc;
struct DmaHandlerList gMarioAnimsBuf;
struct DmaHandlerList gDemoInputsBuf;

// General timer that runs as the game starts
u32 gGlobalTimer = 0;

#ifndef RNG_SEED
static u32 sInputTiming;
#endif
static s32 sRngStarted;

void game_start_rng_session(void) {
    if (sRngStarted) {
        return;
    }
    sRngStarted = TRUE;
#ifdef RNG_SEED
    rng_seed(RNG_SEED);
#else
    rng_seed(sInputTiming ^ osGetCount() ^ (gGlobalTimer * 0x9e3779b9u));
#endif
}
#if JRB_PERF_TRIALS
volatile u32 gJrbDeadlineTrace = FALSE;
volatile u32 gJrbTraceIndices[JRB_TRACE_EVENT_COUNT];
struct JrbTraceRecord gJrbTraceStart[JRB_TRACE_LENGTH];
struct JrbTraceRecord gJrbTraceWait[JRB_TRACE_LENGTH];
struct JrbTraceRecord gJrbTraceSubmit[JRB_TRACE_LENGTH];
struct JrbTraceRecord gJrbTraceEnd[JRB_TRACE_LENGTH];
struct JrbTraceRecord gJrbTraceRetrace[JRB_TRACE_LENGTH];
struct JrbTraceRecord gJrbTraceDone[JRB_TRACE_LENGTH];
struct JrbTraceRecord gJrbTraceAudioStart[JRB_TRACE_LENGTH];
struct JrbTraceRecord gJrbTraceAudioEnd[JRB_TRACE_LENGTH];

void jrb_perf_trace(enum JrbTraceEvent event, struct JrbTraceRecord *ring, u32 detail) {
    if (!gJrbDeadlineTrace) {
        return;
    }

    // Each event has one producer. Publish the index after the complete record so
    // a debugger can safely bound its read to the most recent ring-length entries.
    u32 index = gJrbTraceIndices[event];
    struct JrbTraceRecord *record = &ring[index % JRB_TRACE_LENGTH];
    record->clock = osGetCount();
    record->frame = gGlobalTimer;
    record->vi = *(volatile u32 *) &gNumVblanks;
    record->detail = detail;
    gJrbTraceIndices[event] = index + 1;
}
#endif

// Indices of the presented and next render buffers.
u16 sRenderedFramebuffer = 0;
u16 sRenderingFramebuffer = 0;
u8 gFrameGammaDither[FRAMEBUFFER_COUNT];

// Goddard Vblank Function Caller
void (*gGoddardVblankCallback)(void) = NULL;

// Defined player slots. Anything above MAX_NUM_PLAYERS should not be used.
struct Controller *const gPlayer1Controller = &gControllers[0];
struct Controller *const gPlayer2Controller = &gControllers[1];
struct Controller *const gPlayer3Controller = &gControllers[2];
struct Controller *const gPlayer4Controller = &gControllers[3];

// Title Screen Demo Handler
struct DemoInput *gCurrDemoInput = NULL;
u16 gDemoInputListID = 0;
struct DemoInput gRecordedDemoInput = { 0 };

// Display
// ----------------------------------------------------------------------------------------------------

/**
 * Sets the initial RDP (Reality Display Processor) rendering settings.
 */
const Gfx init_rdp[] = {
    gsDPPipeSync(),
    gsDPPipelineMode(G_PM_NPRIMITIVE),

    gsDPSetScissor(G_SC_NON_INTERLACE, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),

    gsDPSetTextureLOD(G_TL_TILE),
    gsDPSetTextureLUT(G_TT_NONE),
    gsDPSetTextureDetail(G_TD_CLAMP),
    gsDPSetTexturePersp(G_TP_PERSP),
    gsDPSetTextureFilter(G_TF_BILERP),
    gsDPSetTextureConvert(G_TC_FILT),

    gsDPSetCombineKey(G_CK_NONE),
    gsDPSetAlphaCompare(G_AC_NONE),
    gsDPSetDepthSource(G_ZS_PIXEL),
    gsDPSetBlendColor(0, 0, 0, 0),
    gsDPSetRenderMode(G_RM_OPA_SURF, G_RM_OPA_SURF2),
    gsDPSetColorDither(G_CD_MAGICSQ),
    gsDPSetCycleType(G_CYC_FILL),
    gsDPSetAlphaDither(G_AD_PATTERN),
    gsSPEndDisplayList(),
};

/**
 * Sets the initial RSP (Reality Signal Processor) settings.
 */
const Gfx init_rsp[] = {
    gsDPPipeSync(),
    gsSPClearGeometryMode(G_CULL_FRONT | G_FOG | G_LIGHTING
#ifdef G_LIGHTING_POSITIONAL
                          | G_LIGHTING_POSITIONAL
#endif
                          | G_TEXTURE_GEN | G_TEXTURE_GEN_LINEAR | G_LOD),
    gsSPSetGeometryMode(G_SHADE | G_SHADING_SMOOTH | G_CULL_BACK | G_LIGHTING),
    gsSPTexture(0, 0, 0, G_TX_RENDERTILE, G_OFF),
#ifdef USE_FRUSTRATIO2
    gsSPClipRatio(FRUSTRATIO_2),
#else
    gsSPClipRatio(FRUSTRATIO_1),
#endif
    gsSPEndDisplayList(),
};

#ifdef S2DEX_TEXT_ENGINE
void my_rdp_init(void) {
    gSPDisplayList(gDisplayListHead++, init_rdp);
}

void my_rsp_init(void) {
    gSPDisplayList(gDisplayListHead++, init_rsp);
}
#endif

/**
 * Initialize the z buffer for the current frame.
 */
void init_z_buffer(s32 resetZB) {
    if (!resetZB) {
        return;
    }
    Gfx *tempGfxHead = gDisplayListHead;
    const u32 clearDepth = GPACK_ZDZ(G_MAXFBZ, 0);

    gDPPipeSync(tempGfxHead++);

    gDPSetDepthSource(tempGfxHead++, G_ZS_PIXEL);
    gDPSetDepthImage(tempGfxHead++, gPhysicalZBuffer);

    gDPSetColorImage(tempGfxHead++, G_IM_FMT_RGBA, G_IM_SIZ_16b, SCREEN_WIDTH, gPhysicalZBuffer);
    gDPSetFillColor(tempGfxHead++, (clearDepth << 16) | clearDepth);

    gDPFillRectangle(tempGfxHead++, 0, gBorderHeight, SCREEN_WIDTH - 1,
                     SCREEN_HEIGHT - 1 - gBorderHeight);

    gDisplayListHead = tempGfxHead;
}

/**
 * Set the RDP color target and scissor for the current frame.
 */
void select_framebuffer(void) {
    Gfx *tempGfxHead = gDisplayListHead;

    gDPPipeSync(tempGfxHead++);

    gDPSetCycleType(tempGfxHead++, G_CYC_1CYCLE);
    gDPSetColorImage(tempGfxHead++, G_IM_FMT_RGBA, G_IM_SIZ_16b, SCREEN_WIDTH,
                     gPhysicalFramebuffers[sRenderingFramebuffer]);
    gDPSetScissor(tempGfxHead++, G_SC_NON_INTERLACE, 0, gBorderHeight, SCREEN_WIDTH,
                  SCREEN_HEIGHT - gBorderHeight);

    gDisplayListHead = tempGfxHead;
}

/**
 * Clear the framebuffer and fill it with a 32-bit color.
 * Information about the color argument: https://jrra.zone/n64/doc/n64man/gdp/gDPSetFillColor.htm
 */
void clear_framebuffer(s32 color) {
    Gfx *tempGfxHead = gDisplayListHead;

    gDPPipeSync(tempGfxHead++);

    gDPSetRenderMode(tempGfxHead++, G_RM_OPA_SURF, G_RM_OPA_SURF2);
    gDPSetCycleType(tempGfxHead++, G_CYC_FILL);

    gDPSetFillColor(tempGfxHead++, color);
    gDPFillRectangle(tempGfxHead++, GFX_DIMENSIONS_RECT_FROM_LEFT_EDGE(0), gBorderHeight,
                     GFX_DIMENSIONS_RECT_FROM_RIGHT_EDGE(0) - 1, SCREEN_HEIGHT - gBorderHeight - 1);

    gDPPipeSync(tempGfxHead++);

    gDPSetCycleType(tempGfxHead++, G_CYC_1CYCLE);

    gDisplayListHead = tempGfxHead;
}

/**
 * Resets the viewport, readying it for the final image.
 */
void clear_viewport(Vp *viewport, s32 color) {
    s16 vpUlx = (viewport->vp.vtrans[0] - viewport->vp.vscale[0]) / 4 + 1;
    s16 vpUly = (viewport->vp.vtrans[1] - viewport->vp.vscale[1]) / 4 + 1;
    s16 vpLrx = (viewport->vp.vtrans[0] + viewport->vp.vscale[0]) / 4 - 2;
    s16 vpLry = (viewport->vp.vtrans[1] + viewport->vp.vscale[1]) / 4 - 2;

#ifdef WIDESCREEN
    vpUlx = GFX_DIMENSIONS_RECT_FROM_LEFT_EDGE(vpUlx);
    vpLrx = GFX_DIMENSIONS_RECT_FROM_RIGHT_EDGE(SCREEN_WIDTH - vpLrx);
#endif

    Gfx *tempGfxHead = gDisplayListHead;

    gDPPipeSync(tempGfxHead++);

    gDPSetRenderMode(tempGfxHead++, G_RM_OPA_SURF, G_RM_OPA_SURF2);
    gDPSetCycleType(tempGfxHead++, G_CYC_FILL);

    gDPSetFillColor(tempGfxHead++, color);
    gDPFillRectangle(tempGfxHead++, vpUlx, vpUly, vpLrx, vpLry);

    gDPPipeSync(tempGfxHead++);

    gDPSetCycleType(tempGfxHead++, G_CYC_1CYCLE);

    gDisplayListHead = tempGfxHead;
}

/**
 * Draw the horizontal screen borders.
 */
void draw_screen_borders(void) {
    Gfx *tempGfxHead = gDisplayListHead;

    gDPPipeSync(tempGfxHead++);

    gDPSetScissor(tempGfxHead++, G_SC_NON_INTERLACE, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    gDPSetRenderMode(tempGfxHead++, G_RM_OPA_SURF, G_RM_OPA_SURF2);
    gDPSetCycleType(tempGfxHead++, G_CYC_FILL);

    gDPSetFillColor(tempGfxHead++, GPACK_RGBA5551(0, 0, 0, 0) << 16 | GPACK_RGBA5551(0, 0, 0, 0));

    if (gBorderHeight) {
        gDPFillRectangle(tempGfxHead++, GFX_DIMENSIONS_RECT_FROM_LEFT_EDGE(0), 0,
                         GFX_DIMENSIONS_RECT_FROM_RIGHT_EDGE(0) - 1, gBorderHeight - 1);
        gDPFillRectangle(tempGfxHead++, GFX_DIMENSIONS_RECT_FROM_LEFT_EDGE(0),
                         SCREEN_HEIGHT - gBorderHeight, GFX_DIMENSIONS_RECT_FROM_RIGHT_EDGE(0) - 1,
                         SCREEN_HEIGHT - 1);
    }

    gDisplayListHead = tempGfxHead;
}

/**
 * Defines the viewport scissoring rectangle.
 * Scissoring: https://jrra.zone/n64/doc/pro-man/pro12/12-03.htm#01
 */
void make_viewport_clip_rect(Vp *viewport) {
    s16 vpUlx = (viewport->vp.vtrans[0] - viewport->vp.vscale[0]) / 4 + 1;
    s16 vpPly = (viewport->vp.vtrans[1] - viewport->vp.vscale[1]) / 4 + 1;
    s16 vpLrx = (viewport->vp.vtrans[0] + viewport->vp.vscale[0]) / 4 - 1;
    s16 vpLry = (viewport->vp.vtrans[1] + viewport->vp.vscale[1]) / 4 - 1;

    gDPSetScissor(gDisplayListHead++, G_SC_NON_INTERLACE, vpUlx, vpPly, vpLrx, vpLry);
}

static s32 video_low_latency_enabled(void) {
#if VIDEO_LOW_LATENCY && !defined(UNLOCK_FPS)
    // These emulators already display graphics tasks directly through their HLE path.
    return !(gEmulator & INSTANT_INPUT_WHITELIST);
#else
    return FALSE;
#endif
}

// The VI can add a one-bit colour variation even to pure black. Change the
// setting with the presented buffer, which can lag behind the game thread.
static void queue_framebuffer(u16 framebuffer) {
    static u8 gammaDither;
    if (gammaDither != gFrameGammaDither[framebuffer]) {
        gammaDither = gFrameGammaDither[framebuffer];
        osViSetSpecialFeatures(gammaDither ? OS_VI_GAMMA_DITHER_ON : OS_VI_GAMMA_DITHER_OFF);
    }
    osViSwapBuffer((void *) PHYSICAL_TO_VIRTUAL(gPhysicalFramebuffers[framebuffer]));
}

// Only the DP-complete handler may publish a buffer that the RDP has finished.
void game_present_completed_frame(u16 framebuffer) {
    queue_framebuffer(framebuffer);
    sRenderedFramebuffer = framebuffer;
}

/**
 * Initializes the Fast3D OSTask structure.
 * If you plan on using gSPLoadUcode, make sure to add OS_TASK_LOADABLE to the flags member.
 */
void create_gfx_task_structure(void) {
    s32 entries = gDisplayListHead - gGfxPool->buffer;

    gGfxSPTask->framebuffer = sRenderingFramebuffer;
    gGfxSPTask->presentOnComplete = video_low_latency_enabled();
    gGfxSPTask->msgqueue = &gGfxVblankQueue;
    gGfxSPTask->msg = (OSMesg) 2;
    gGfxSPTask->task.t.type = M_GFXTASK;
    gGfxSPTask->task.t.ucode_boot = rspbootTextStart;
    gGfxSPTask->task.t.ucode_boot_size = ((u8 *) rspbootTextEnd - (u8 *) rspbootTextStart);
    gGfxSPTask->task.t.flags = (OS_TASK_LOADABLE | OS_TASK_DP_WAIT);
#ifdef L3DEX2_ALONE
    gGfxSPTask->task.t.ucode = gspL3DEX2_fifoTextStart;
    gGfxSPTask->task.t.ucode_data = gspL3DEX2_fifoDataStart;
    gGfxSPTask->task.t.ucode_size = ((u8 *) gspL3DEX2_fifoTextEnd - (u8 *) gspL3DEX2_fifoTextStart);
    gGfxSPTask->task.t.ucode_data_size =
        ((u8 *) gspL3DEX2_fifoDataEnd - (u8 *) gspL3DEX2_fifoDataStart);
#elif F3DZEX_GBI_2
    gGfxSPTask->task.t.ucode = gspF3DZEX2_PosLight_fifoTextStart;
    gGfxSPTask->task.t.ucode_data = gspF3DZEX2_PosLight_fifoDataStart;
    gGfxSPTask->task.t.ucode_size =
        ((u8 *) gspF3DZEX2_PosLight_fifoTextEnd - (u8 *) gspF3DZEX2_PosLight_fifoTextStart);
    gGfxSPTask->task.t.ucode_data_size =
        ((u8 *) gspF3DZEX2_PosLight_fifoDataEnd - (u8 *) gspF3DZEX2_PosLight_fifoDataStart);
#elif F3DZEX_NON_GBI_2
    gGfxSPTask->task.t.ucode = gspF3DZEX2_NoN_PosLight_fifoTextStart;
    gGfxSPTask->task.t.ucode_data = gspF3DZEX2_NoN_PosLight_fifoDataStart;
    gGfxSPTask->task.t.ucode_size =
        ((u8 *) gspF3DZEX2_NoN_PosLight_fifoTextEnd - (u8 *) gspF3DZEX2_NoN_PosLight_fifoTextStart);
    gGfxSPTask->task.t.ucode_data_size =
        ((u8 *) gspF3DZEX2_NoN_PosLight_fifoDataEnd - (u8 *) gspF3DZEX2_NoN_PosLight_fifoDataStart);
#elif F3DEX2PL_GBI
    gGfxSPTask->task.t.ucode = gspF3DEX2_PosLight_fifoTextStart;
    gGfxSPTask->task.t.ucode_data = gspF3DEX2_PosLight_fifoDataStart;
    gGfxSPTask->task.t.ucode_size =
        ((u8 *) gspF3DEX2_PosLight_fifoTextEnd - (u8 *) gspF3DEX2_PosLight_fifoTextStart);
    gGfxSPTask->task.t.ucode_data_size =
        ((u8 *) gspF3DEX2_PosLight_fifoDataEnd - (u8 *) gspF3DEX2_PosLight_fifoDataStart);
#elif F3DEX_GBI_2
    gGfxSPTask->task.t.ucode = gspF3DEX2_fifoTextStart;
    gGfxSPTask->task.t.ucode_data = gspF3DEX2_fifoDataStart;
    gGfxSPTask->task.t.ucode_size = ((u8 *) gspF3DEX2_fifoTextEnd - (u8 *) gspF3DEX2_fifoTextStart);
    gGfxSPTask->task.t.ucode_data_size =
        ((u8 *) gspF3DEX2_fifoDataEnd - (u8 *) gspF3DEX2_fifoDataStart);
#elif F3DEX_GBI
    gGfxSPTask->task.t.ucode = gspF3DEX_fifoTextStart;
    gGfxSPTask->task.t.ucode_data = gspF3DEX_fifoDataStart;
    gGfxSPTask->task.t.ucode_size = ((u8 *) gspF3DEX_fifoTextEnd - (u8 *) gspF3DEX_fifoTextStart);
    gGfxSPTask->task.t.ucode_data_size = ((u8 *) gspF3DEX_fifoDataEnd - (u8 *) gspF3DEX_fifoDataStart);
#elif SUPER3D_GBI
    gGfxSPTask->task.t.ucode = gspSuper3DTextStart;
    gGfxSPTask->task.t.ucode_data = gspSuper3DDataStart;
    gGfxSPTask->task.t.ucode_size = ((u8 *) gspSuper3DTextEnd - (u8 *) gspSuper3DTextStart);
    gGfxSPTask->task.t.ucode_data_size = ((u8 *) gspSuper3DDataEnd - (u8 *) gspSuper3DDataStart);
#else
    gGfxSPTask->task.t.ucode = gspFast3D_fifoTextStart;
    gGfxSPTask->task.t.ucode_data = gspFast3D_fifoDataStart;
    gGfxSPTask->task.t.ucode_size = ((u8 *) gspFast3D_fifoTextEnd - (u8 *) gspFast3D_fifoTextStart);
    gGfxSPTask->task.t.ucode_data_size =
        ((u8 *) gspFast3D_fifoDataEnd - (u8 *) gspFast3D_fifoDataStart);
#endif
    gGfxSPTask->task.t.dram_stack = (u64 *) gGfxSPTaskStack;
    gGfxSPTask->task.t.dram_stack_size = SP_DRAM_STACK_SIZE8;
    gGfxSPTask->task.t.output_buff = gGfxSPTaskOutputBuffer;
    gGfxSPTask->task.t.output_buff_size =
        (u64 *) ((u8 *) gGfxSPTaskOutputBuffer + sizeof(gGfxSPTaskOutputBuffer));
    gGfxSPTask->task.t.data_ptr = (u64 *) &gGfxPool->buffer;
    gGfxSPTask->task.t.data_size = entries * sizeof(Gfx);
    gGfxSPTask->task.t.yield_data_ptr = (u64 *) gGfxSPTaskYieldBuffer;
    gGfxSPTask->task.t.yield_data_size = OS_YIELD_DATA_SIZE;

    // NOTE: 'entries' is not representative of the right-side allocations coming from the GFX pool; do
    // not use that variable here.
    assertf((u8 *) gDisplayListHead <= gGfxPoolEnd, "GFX pool exceeded: %d command(s) over!",
            ((s32) gGfxPoolEnd - (s32) gDisplayListHead) / sizeof(Gfx));
}

/**
 * Set default RCP (Reality Co-Processor) settings.
 */
void init_rcp(s32 resetZB) {
    move_segment_table_to_dmem();
    gSPDisplayList(gDisplayListHead++, init_rdp);
    gSPDisplayList(gDisplayListHead++, init_rsp);
    init_z_buffer(resetZB);
    select_framebuffer();
}

// TMEM has 512 words and each RGBA16 row starts on a word boundary.
#define PAUSE_BLEND_LINE_WORDS(width) (((width) * G_IM_SIZ_16b_BYTES + 7) / 8)
#define PAUSE_BLEND_STRIP_HEIGHT(width) (512 / PAUSE_BLEND_LINE_WORDS(width))
#define PAUSE_BLEND_STRIP_COUNT(width)                                                                 \
    ((SCREEN_HEIGHT + PAUSE_BLEND_STRIP_HEIGHT(width) - 1) / PAUSE_BLEND_STRIP_HEIGHT(width))
#define PAUSE_BLEND_REGION_COMMANDS(width, height)                                                     \
    (18 + 7 * (((height) + PAUSE_BLEND_STRIP_HEIGHT(width) - 1) / PAUSE_BLEND_STRIP_HEIGHT(width)))
// Each image has 17 setup commands, seven per strip and a final pipe sync.
#define PAUSE_BLEND_IMAGE_COMMANDS(width) (18 + 7 * PAUSE_BLEND_STRIP_COUNT(width))
#define PAUSE_BLEND_RESTORE_COMMANDS 5
#define PAUSE_BLEND_FRAME_COMMANDS                                                                     \
    (PAUSE_BLEND_IMAGE_COMMANDS(SCREEN_WIDTH) + PAUSE_BLEND_RESTORE_COMMANDS)
#define PAUSE_BLEND_SAVE_COMMANDS (PAUSE_BLEND_FRAME_COMMANDS + 3)

// Round each cached list up to a 16-byte boundary for writeback.
#define INPUT_BACKDROP_SETUP_COMMANDS 18
#define INPUT_BACKDROP_BAND_COMMANDS 8
#define PAUSE_BLEND_BACKGROUND_COMMANDS                                                                \
    (INPUT_BACKDROP_SETUP_COMMANDS                                                                     \
     + PAUSE_BLEND_STRIP_COUNT(INPUT_DISPLAY_BACKGROUND_WIDTH) * INPUT_BACKDROP_BAND_COMMANDS)
#ifdef INPUT_DISPLAY
#if FRAMEBUFFER_COUNT == 2
#define INPUT_DISPLAY_BACKGROUND_COUNT 1
#else
#define INPUT_DISPLAY_BACKGROUND_COUNT 2
#endif
struct InputDisplayBuffers {
    // Two-framebuffer fades bake the clean strip into their saved image before it is overwritten.
    u16 *backgrounds[INPUT_DISPLAY_BACKGROUND_COUNT];
    ALIGNED16 Gfx backgroundCopy[FRAMEBUFFER_COUNT][PAUSE_BLEND_BACKGROUND_COMMANDS];
    s32 backgroundTop;
    s32 backgroundCopyWidth;
    s32 cacheRequested;
};
static struct InputDisplayBuffers *sInputDisplayBuffers;
static s32 sInputDisplayAreaReady;
#endif

static struct {
    struct Area *area;
    s16 level;
    u32 frame;
    s32 historyValid;
    s32 wasPaused;
    u16 previousFramebuffer;
    Gfx *displayList;
    Gfx *copyCall;
    Gfx *drawCall;
    Gfx *worldCall;
    u16 source;
    s32 pending;
    s32 active;
    u32 startedFrame;
    u8 alpha;
#ifdef INPUT_DISPLAY
    s32 optionsVisible;
    u32 inputBackgroundFrame;
    s32 latestInputBackgroundValid;
    s32 inputBlendSourceValid;
    s32 inputBackgroundUnavailable;
    u8 latestInputBackground;
    u8 latestGapTop, latestGapBottom;
    u8 sourceGapTop, sourceGapBottom;
    u8 latestInputBackgroundWidth;
    u8 inputBlendWidth;
    u8 inputBlendSource;
#endif
} sPauseBlend;

static Gfx *pause_blend_emit_strip(Gfx *dl, s32 left, s32 right, s32 top, s32 y, s32 bottom, s32 copy) {
    gDPLoadSync(dl++);
    gDPLoadTile(dl++, G_TX_LOADTILE, left << 2, y << 2, (right - 1) << 2, (bottom - 1) << 2);
    gDPPipeSync(dl++);
    gDPSetTileSize(dl++, G_TX_RENDERTILE, left << 2, y << 2, (right - 1) << 2, (bottom - 1) << 2);
    // Copy includes its lower/right edges; one-cycle drawing excludes them.
    gSPTextureRectangle(dl++, left << 2, (y + top) << 2, (right - copy) << 2,
                        (bottom + top - copy) << 2, G_TX_RENDERTILE, left << 5, y << 5,
                        (copy ? 4 : 1) << 10, 1 << 10);
    return dl;
}

static Gfx *pause_blend_draw_region_gap(Gfx *dl, const void *image, s32 width, s32 left, s32 right,
                                        s32 top, s32 height, s32 copy, u8 alpha, s32 skipTop,
                                        s32 skipBottom) {
    s32 lineWords = PAUSE_BLEND_LINE_WORDS(right - left);
    s32 stripHeight = 512 / lineWords;

    gDPPipeSync(dl++);
    gDPSetScissor(dl++, G_SC_NON_INTERLACE, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    gDPSetCycleType(dl++, copy ? G_CYC_COPY : G_CYC_1CYCLE);
    gDPSetRenderMode(dl++, copy ? G_RM_NOOP : G_RM_XLU_SURF, copy ? G_RM_NOOP2 : G_RM_XLU_SURF2);
    gDPSetTexturePersp(dl++, G_TP_NONE);
    gDPSetTextureFilter(dl++, G_TF_POINT);
    gDPSetTextureLOD(dl++, G_TL_TILE);
    gDPSetTextureLUT(dl++, G_TT_NONE);
    gDPSetTextureDetail(dl++, G_TD_CLAMP);
    gDPSetAlphaCompare(dl++, G_AC_NONE);
    gDPSetColorDither(dl++, G_CD_DISABLE);
    gDPSetAlphaDither(dl++, G_AD_DISABLE);
    // Framebuffer alpha stores coverage, so use a constant blend weight instead.
    gDPSetCombineLERP(dl++, 0, 0, 0, TEXEL0, 0, 0, 0, PRIMITIVE, 0, 0, 0, TEXEL0, 0, 0, 0, PRIMITIVE);
    gDPSetPrimColor(dl++, 0, 0, 255, 255, 255, alpha);
    // The source and tile descriptors are constant across every strip of this image.
    gDPSetTextureImage(dl++, G_IM_FMT_RGBA, G_IM_SIZ_16b, width, image);
    gDPSetTile(dl++, G_IM_FMT_RGBA, G_IM_SIZ_16b, lineWords, 0, G_TX_LOADTILE, 0, G_TX_CLAMP,
               G_TX_NOMASK, G_TX_NOLOD, G_TX_CLAMP, G_TX_NOMASK, G_TX_NOLOD);
    gDPSetTile(dl++, G_IM_FMT_RGBA, G_IM_SIZ_16b, lineWords, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP,
               G_TX_NOMASK, G_TX_NOLOD, G_TX_CLAMP, G_TX_NOMASK, G_TX_NOLOD);

    for (s32 y = 0; y < height;) {
        if (y == skipTop) {
            y = skipBottom;
            if (y >= height) {
                break;
            }
        }
        s32 bottom = MIN(y + stripHeight, y < skipTop ? skipTop : height);
        dl = pause_blend_emit_strip(dl, left, right, top, y, bottom, copy);
        y = bottom;
    }
    gDPPipeSync(dl++);
    return dl;
}

static Gfx *pause_blend_draw_region(Gfx *dl, const void *image, s32 width, s32 left, s32 right, s32 top,
                                    s32 height, s32 copy, u8 alpha) {
    return pause_blend_draw_region_gap(dl, image, width, left, right, top, height, copy, alpha, 0, 0);
}

static Gfx *pause_blend_draw_image(Gfx *dl, const void *image, s32 width, s32 left, s32 right, s32 copy,
                                   u8 alpha) {
    return pause_blend_draw_region(dl, image, width, left, right, 0, SCREEN_HEIGHT, copy, alpha);
}

static void *sPauseImage;

static void release_pause_image(void) {
    if (sPauseImage != NULL) {
        wait_for_graphics_task();
        if (main_pool_free_pause_image(sPauseImage)) {
            sPauseImage = NULL;
        }
    }
}

static s32 framebuffer_in_use_by_vi(u16 index) {
    void *target = (void *) PHYSICAL_TO_VIRTUAL(gPhysicalFramebuffers[index]);
    // Check next first so a retrace moving the buffer to current cannot hide it.
    return osViGetNextFramebuffer() == target || osViGetCurrentFramebuffer() == target;
}

static u16 pause_blend_copy_target(void) {
#if FRAMEBUFFER_COUNT == 3
    u16 spare = (sRenderingFramebuffer + 1) % FRAMEBUFFER_COUNT;
    // Only the preceding task can still publish, and it renders to a different buffer.
    if (!framebuffer_in_use_by_vi(spare)) {
        return spare;
    }
#endif
    return FRAMEBUFFER_COUNT;
}

static uintptr_t pause_blend_source_address(u16 source) {
    if (source == FRAMEBUFFER_COUNT) {
        return VIRTUAL_TO_PHYSICAL(sPauseImage);
    }
    return gPhysicalFramebuffers[source];
}

static Gfx *pause_blend_draw_framebuffer(Gfx *dl, u16 source, s32 left, s32 copy, u8 alpha) {
    dl = pause_blend_draw_image(dl, (const void *) pause_blend_source_address(source), SCREEN_WIDTH,
                                left, SCREEN_WIDTH, copy, alpha);
#ifdef INPUT_DISPLAY
    if (left > 0) {
        s32 top = sInputDisplayBuffers->backgroundTop;
        if (top > 0) {
            dl = pause_blend_draw_region(dl, (const void *) pause_blend_source_address(source),
                                         SCREEN_WIDTH, 0, left, 0, top, copy, alpha);
        }
        s32 gapTop = MAX(top, sPauseBlend.sourceGapTop);
        s32 gapBottom = MAX(top, sPauseBlend.sourceGapBottom);
        dl = pause_blend_draw_region_gap(
            dl, sInputDisplayBuffers->backgrounds[sPauseBlend.inputBlendSource],
            INPUT_DISPLAY_BACKGROUND_WIDTH, 0, left, top, SCREEN_HEIGHT - top, copy, alpha,
            gapTop - top, gapBottom - top);
        if (gapTop < gapBottom) {
            const void *gapImage = (const void *) (pause_blend_source_address(source)
                                                   + gapTop * SCREEN_WIDTH * sizeof(u16));
            dl = pause_blend_draw_region(dl, gapImage, SCREEN_WIDTH, 0, left, gapTop,
                                         gapBottom - gapTop, copy, alpha);
        }
    }
#endif
    return dl;
}

#ifdef INPUT_DISPLAY
static s32 pause_blend_input_width(void) {
    return MAX(0, MIN(INPUT_DISPLAY_BACKGROUND_WIDTH,
                      GFX_DIMENSIONS_RECT_FROM_LEFT_EDGE(input_display_background_right())));
}
#endif

static u32 pause_blend_frame_commands(s32 left) {
    u32 commands = PAUSE_BLEND_FRAME_COMMANDS;
#ifdef INPUT_DISPLAY
    if (left > 0) {
        s32 top = sInputDisplayBuffers->backgroundTop;
        commands = PAUSE_BLEND_IMAGE_COMMANDS(SCREEN_WIDTH - left)
                   + PAUSE_BLEND_REGION_COMMANDS(left, SCREEN_HEIGHT - top)
                   + PAUSE_BLEND_RESTORE_COMMANDS;
        s32 gapHeight = (s32) sPauseBlend.sourceGapBottom - sPauseBlend.sourceGapTop;
        if (gapHeight > 0) {
            // A gap can also force one extra strip on the clean source.
            commands += PAUSE_BLEND_REGION_COMMANDS(left, gapHeight) + 7;
        }
        if (top > 0) {
            commands += PAUSE_BLEND_REGION_COMMANDS(left, top);
        }
    }
#else
    (void) left;
#endif
    return commands;
}

static void pause_blend_end_display_list(Gfx *dl) {
    gSPDisplayList(dl++, init_rdp);
    gDPSetPrimColor(dl++, 0, 0, 255, 255, 255, 255);
    gDPSetCycleType(dl++, G_CYC_1CYCLE);
    gDPSetScissor(dl++, G_SC_NON_INTERLACE, 0, gBorderHeight, SCREEN_WIDTH,
                  SCREEN_HEIGHT - gBorderHeight);
    gSPEndDisplayList(dl);
}

void render_pause_world_native(s32 normalViewport) {
    if (!(gEmulator & EMU_PARALLEL_LAUNCHER) || sCurrPlayMode != PLAY_MODE_PAUSED
        || gWarpTransition.isActive || !normalViewport || sPauseBlend.worldCall != NULL
        || gGfxPoolEnd - (u8 *) gDisplayListHead
               < (s32) ((PAUSE_BLEND_FRAME_COMMANDS + 1) * sizeof(Gfx))) {
        return;
    }
    // Keep execution before the HUD, but let the complete frame claim graphics space first.
    sPauseBlend.worldCall = gDisplayListHead++;
    gDPNoOp(sPauseBlend.worldCall);
}

static void finish_pause_world_native(void) {
    Gfx *call = sPauseBlend.worldCall;
    if (call == NULL) {
        return;
    }
    sPauseBlend.worldCall = NULL;
    Gfx *dl = alloc_display_list(PAUSE_BLEND_FRAME_COMMANDS * sizeof(Gfx));
    if (dl == NULL) {
        return;
    }
    gSPDisplayList(call, dl);
    // Sampling the world back into its own framebuffer resolves ParaLLEl's
    // enhanced samples to native pixels. Draw HUD and menu only after this pass.
    dl = pause_blend_draw_image(dl, (const void *) gPhysicalFramebuffers[sRenderingFramebuffer],
                                SCREEN_WIDTH, 0, SCREEN_WIDTH, TRUE, 255);
    pause_blend_end_display_list(dl);
}

s32 pause_screen_blend_active(void) {
    return sPauseBlend.active;
}

void prepare_pause_screen_blend(s32 normalViewport) {
    s32 eligible = gCurrentArea != NULL && gCurrentArea->graphNode != NULL && !gWarpTransition.isActive
                   && !gWarpTransition.pauseRendering && normalViewport;
    s32 paused = sCurrPlayMode == PLAY_MODE_PAUSED;
    s32 continuous = sPauseBlend.historyValid && eligible && sPauseBlend.area == gCurrentArea
                     && sPauseBlend.level == gCurrLevelNum
                     && (u32) (gGlobalTimer - sPauseBlend.frame) == 1;
    s32 changed = continuous && paused != sPauseBlend.wasPaused;
    u32 elapsed;
    // Extra render passes reuse the same saved image and blend, without recopying.
    if (sPauseBlend.historyValid && eligible && gGlobalTimer == sPauseBlend.frame
        && sPauseBlend.area == gCurrentArea && sPauseBlend.level == gCurrLevelNum
        && paused == sPauseBlend.wasPaused) {
        return;
    }
    sPauseBlend.displayList = NULL;
    sPauseBlend.copyCall = NULL;
    if (!continuous) {
        sPauseBlend.active = FALSE;
    }
    if (changed) {
#ifdef INPUT_DISPLAY
        // A previous frame drawn without a clean strip cannot be blended without ghosting.
        sPauseBlend.active = !sPauseBlend.inputBackgroundUnavailable;
        sPauseBlend.inputBlendSourceValid = sPauseBlend.latestInputBackgroundValid
                                            && sPauseBlend.inputBackgroundFrame == sPauseBlend.frame;
        sPauseBlend.inputBlendSource = sPauseBlend.latestInputBackground;
        sPauseBlend.sourceGapTop = sPauseBlend.latestGapTop;
        sPauseBlend.sourceGapBottom = sPauseBlend.latestGapBottom;
        sPauseBlend.inputBlendWidth = sPauseBlend.latestInputBackgroundWidth;
#else
        sPauseBlend.active = TRUE;
#endif
        sPauseBlend.source = sPauseBlend.previousFramebuffer;
        sPauseBlend.startedFrame = gGlobalTimer;
    }
    elapsed = (u32) (gGlobalTimer - sPauseBlend.startedFrame);
    if (elapsed >= PAUSE_BLEND_FRAMES) {
        sPauseBlend.active = FALSE;
    }
#ifdef INPUT_DISPLAY
    // Start closes Options after its text has been drawn. Keep the input strip hidden
    // while that page is on screen, including every frame that samples it during resume.
    sPauseBlend.optionsVisible =
        gOptionsMenu.open || (sPauseBlend.active && sPauseBlend.optionsVisible);
#endif
    sPauseBlend.pending = sPauseBlend.active;
    sPauseBlend.alpha =
        sPauseBlend.active ? 255 * (PAUSE_BLEND_FRAMES - elapsed) / (PAUSE_BLEND_FRAMES + 1) : 0;
    sPauseBlend.historyValid = eligible;
    sPauseBlend.area = gCurrentArea;
    sPauseBlend.level = gCurrLevelNum;
    sPauseBlend.frame = gGlobalTimer;
    sPauseBlend.wasPaused = paused;
    sPauseBlend.previousFramebuffer = sRenderingFramebuffer;
    if (!sPauseBlend.pending) {
        release_pause_image();
        return;
    }

    s32 copy = sPauseBlend.source == sRenderingFramebuffer;
#if defined(INPUT_DISPLAY) && FRAMEBUFFER_COUNT == 2
    // Read the previous clean strip before this frame's capture replaces it.
    copy |= changed && sPauseBlend.inputBlendSourceValid;
#endif
    if (copy) {
        // Fill this call after scene construction, when its remaining graphics
        // space is known. The RDP will still execute the copy before scene drawing.
        sPauseBlend.copyCall = gDisplayListHead++;
        gDPNoOp(sPauseBlend.copyCall);
    }
}

void render_pause_screen_blend(void) {
    if (sPauseBlend.pending && sPauseBlend.drawCall == NULL) {
        // Leave the call in scene order, but allocate the fade after the overlay is emitted.
        sPauseBlend.drawCall = gDisplayListHead++;
        gDPNoOp(sPauseBlend.drawCall);
    } else if (sPauseBlend.displayList != NULL) {
        gSPDisplayList(gDisplayListHead++, sPauseBlend.displayList);
    }
}

static void finish_pause_screen_blend(void) {
    Gfx *call = sPauseBlend.drawCall;
    if (call == NULL) {
        return;
    }
    sPauseBlend.drawCall = NULL;
    sPauseBlend.pending = FALSE;

    s32 copy = sPauseBlend.copyCall != NULL;
    s32 left = 0;
#ifdef INPUT_DISPLAY
    if (sPauseBlend.inputBlendSourceValid) {
        left = sPauseBlend.inputBlendWidth;
    }
#endif
    u32 copyCommands = PAUSE_BLEND_SAVE_COMMANDS;
    s32 copyLeft = 0;
#if defined(INPUT_DISPLAY) && FRAMEBUFFER_COUNT == 2
    if (copy) {
        copyLeft = left;
        copyCommands = pause_blend_frame_commands(copyLeft) + 3;
        left = 0;
    }
#endif
    u32 drawCommands = pause_blend_frame_commands(left);
    u32 size = (drawCommands + (copy ? copyCommands : 0)) * sizeof(Gfx);
    if (gGfxPoolEnd - (u8 *) gDisplayListHead < (s32) size) {
        sPauseBlend.active = FALSE;
        return;
    }
    u16 source = copy ? pause_blend_copy_target() : sPauseBlend.source;
    if (copy && source == FRAMEBUFFER_COUNT && sPauseImage == NULL) {
        sPauseImage = main_pool_alloc_pause_image(sizeof(gFramebuffers[0]));
        if (sPauseImage == NULL) {
            sPauseBlend.active = FALSE;
            return;
        }
        if (gEmulator & (EMU_MUPEN | EMU_PROJECT64)) {
            // GLideN64 compares RDRAM against its cached color target. Level loads
            // reuse this block for compressed data, so give every snapshot the
            // same backing bytes before the RDP copies the previous screen.
            bzero(sPauseImage, sizeof(gFramebuffers[0]));
            osWritebackDCache(sPauseImage, sizeof(gFramebuffers[0]));
        } else {
            osInvalDCache(sPauseImage, sizeof(gFramebuffers[0]));
        }
    }
    Gfx *storage = alloc_display_list(size);
    if (storage == NULL) {
        sPauseBlend.active = FALSE;
        return;
    }
    Gfx *dl;
    if (copy) {
        // Keep the old frame before rendering reuses its buffer.
        dl = storage;
        gDPPipeSync(dl++);
        gDPSetColorImage(dl++, G_IM_FMT_RGBA, G_IM_SIZ_16b, SCREEN_WIDTH,
                         pause_blend_source_address(source));
        dl = pause_blend_draw_framebuffer(dl, sPauseBlend.source, copyLeft, TRUE, 255);
        gDPSetColorImage(dl++, G_IM_FMT_RGBA, G_IM_SIZ_16b, SCREEN_WIDTH,
                         gPhysicalFramebuffers[sRenderingFramebuffer]);
        pause_blend_end_display_list(dl);
        gSPDisplayList(sPauseBlend.copyCall, storage);
        // Retain the original image for the remaining blend frames, preserving
        // it again if framebuffer rotation reaches its buffer before we finish.
        sPauseBlend.source = source;
#if defined(INPUT_DISPLAY) && FRAMEBUFFER_COUNT == 2
        // The saved image now includes the clean background and no longer reads the live strip.
        sPauseBlend.inputBlendSourceValid = FALSE;
#endif
    }
    sPauseBlend.displayList = storage + (copy ? copyCommands : 0);
    dl = pause_blend_draw_framebuffer(sPauseBlend.displayList, source, left, FALSE, sPauseBlend.alpha);
    pause_blend_end_display_list(dl);
    gSPDisplayList(call, sPauseBlend.displayList);
}

#ifdef INPUT_DISPLAY
static Gfx *sDebugOverlayDisplayList;

void prepare_debug_overlay(void) {
    Gfx *skip = gDisplayListHead++;
    sDebugOverlayDisplayList = gDisplayListHead;
    // Generate this list before the blend's allocation, then execute it above live inputs.
    profiler_print_times();
    render_text_labels();
#ifdef PUPPYPRINT
    puppyprint_print_deferred();
#endif
#ifdef PUPPYPRINT_DEBUG
    puppyprint_render_profiler();
#endif
    gSPEndDisplayList(gDisplayListHead++);
    gSPBranchList(skip, gDisplayListHead);
}

static void release_input_display_buffers(void) {
    if (sInputDisplayBuffers != NULL) {
        wait_for_graphics_task();
        if (main_pool_free_resident(sInputDisplayBuffers)) {
            input_display_set_history_cache(NULL, NULL);
            input_display_set_finished_cache(NULL);
            sInputDisplayBuffers = NULL;
            sPauseBlend.inputBlendSourceValid = FALSE;
            sPauseBlend.latestInputBackgroundValid = FALSE;
        }
    }
}

static void update_input_display_buffers(s32 enabled) {
    if (!enabled) {
        // An active fade can still use a strip from before the overlay was disabled.
        if (!sPauseBlend.active || !sPauseBlend.inputBlendSourceValid) {
            if (sPauseImage != NULL) {
                return;
            }
            release_input_display_buffers();
        }
        return;
    }
    s32 top = input_display_background_top();
    s32 cache = input_display_history_cache_enabled();
    if (sInputDisplayBuffers != NULL
        && (sInputDisplayBuffers->backgroundTop != top || sInputDisplayBuffers->cacheRequested != cache)
        && !sPauseBlend.active) {
        release_input_display_buffers();
    }
    if (!sInputDisplayAreaReady || sInputDisplayBuffers != NULL) {
        return;
    }
    if (sPauseImage != NULL) {
        return;
    }
    // Both the strips and the pause image directly below this block are RDP color targets.
    u32 headerSize = ALIGN64(sizeof(*sInputDisplayBuffers));
    u32 stripSize = ALIGN64((SCREEN_HEIGHT - top) * INPUT_DISPLAY_BACKGROUND_WIDTH * sizeof(u16));
    u32 glyphSize = ALIGN16(ARRAY_COUNT(gGfxPools) * sizeof(struct InputHistoryGlyphs));
    u32 digitSize = INPUT_HISTORY_DIGIT_RUNS * sizeof(struct InputHistoryDigitCommands);
    u32 finishedOffset = ALIGN16(glyphSize + digitSize);
    u32 cacheSize = cache ? ALIGN64(finishedOffset + input_display_finished_cache_size()) : 0;
    u32 backgroundsSize = INPUT_DISPLAY_BACKGROUND_COUNT * stripSize;
    // Leave room for the pause snapshot before reserving optional history commands.
    u32 required = headerSize + backgroundsSize;
    if (cacheSize && main_pool_available() < required + cacheSize + sizeof(gFramebuffers[0])) {
        cacheSize = 0;
    }
    // Optional pause strips must leave space for next frame's master lists.
    // The live overlay still draws when background capture is unavailable.
    if (main_pool_available() < required + cacheSize + 12 * 1024) {
        return;
    }
    sInputDisplayBuffers = main_pool_alloc_resident(required + cacheSize);
    if (sInputDisplayBuffers == NULL) {
        // A later frame can have more free memory or a smaller overlay.
        return;
    }
    // The RDP writes these strips. Invalidate any CPU cache lines from prior use.
    u8 *payload = (u8 *) sInputDisplayBuffers + headerSize;
    for (s32 i = 0; i < INPUT_DISPLAY_BACKGROUND_COUNT; i++) {
        sInputDisplayBuffers->backgrounds[i] = (u16 *) (payload + i * stripSize);
    }
    sInputDisplayBuffers->cacheRequested = cache;
    sInputDisplayBuffers->backgroundTop = top;
    osInvalDCache(payload, backgroundsSize);
    sInputDisplayBuffers->backgroundCopyWidth = 0;
    u8 *historyCache = payload + backgroundsSize;
    input_display_set_history_cache(cacheSize ? (void *) historyCache : NULL,
                                    cacheSize ? (void *) (historyCache + glyphSize) : NULL);
    input_display_set_finished_cache(cacheSize ? historyCache + finishedOffset : NULL);
}

// Band lists use fixed framebuffer addresses and never need in-flight edits.
static void prepare_input_background_copy(s32 width) {
    s32 top = sInputDisplayBuffers->backgroundTop;
    s32 height = SCREEN_HEIGHT - top;
    s32 bandHeight = PAUSE_BLEND_STRIP_HEIGHT(width);

    for (s32 source = 0; source < FRAMEBUFFER_COUNT; source++) {
        Gfx *setup = sInputDisplayBuffers->backgroundCopy[source];
        const void *image =
            (const void *) (gPhysicalFramebuffers[source] + top * SCREEN_WIDTH * sizeof(u16));
        // A zero-height copy emits the 17 setup commands and a trailing pipe sync.
        Gfx *dl = pause_blend_draw_region(setup, image, SCREEN_WIDTH, 0, width, 0, 0, TRUE, 255);
        gSPEndDisplayList(dl - 1);
        for (s32 y = 0; y < height; y += bandHeight) {
            dl = pause_blend_emit_strip(dl, 0, width, 0, y, MIN(y + bandHeight, height), TRUE);
            gSPEndDisplayList(dl++);
        }
        osWritebackDCache(setup, (dl - setup) * sizeof(Gfx));
    }
    sInputDisplayBuffers->backgroundCopyWidth = width;
}

static s32 input_background_band_commands(s32 first, s32 end, s32 height, s32 bandHeight) {
    if (first == end) {
        return 0;
    }

    s32 firstBand = first / bandHeight;
    s32 lastBand = (end - 1) / bandHeight;
    s32 commands = lastBand - firstBand + 1;
    if (first != firstBand * bandHeight) {
        commands += INPUT_BACKDROP_BAND_COMMANDS - 2;
        if (firstBand == lastBand) {
            return commands;
        }
    }
    if (end != MIN((lastBand + 1) * bandHeight, height)) {
        commands += INPUT_BACKDROP_BAND_COMMANDS - 2;
    }
    return commands;
}

static void capture_input_background_band_region(Gfx *setup, s32 width, s32 height, s32 first,
                                                 s32 end) {
    s32 bandHeight = PAUSE_BLEND_STRIP_HEIGHT(width);
    for (s32 y = first; y < end;) {
        s32 band = y / bandHeight;
        s32 boundary = MIN((band + 1) * bandHeight, height);
        s32 bottom = MIN(boundary, end);
        if (y == band * bandHeight && bottom == boundary) {
            Gfx *commands = setup + INPUT_BACKDROP_SETUP_COMMANDS + band * INPUT_BACKDROP_BAND_COMMANDS;
            gSPDisplayList(gDisplayListHead++, VIRTUAL_TO_PHYSICAL(commands));
        } else {
            gDisplayListHead = pause_blend_emit_strip(gDisplayListHead, 0, width, 0, y, bottom, TRUE);
        }
        y = bottom;
    }
}

static s32 capture_input_display_background(s32 overlayCommands) {
    s32 enabled = !sPauseBlend.optionsVisible && !gOptionsMenu.open && input_display_enabled();
    s32 right = pause_blend_input_width();
    u8 target;
    sPauseBlend.inputBackgroundUnavailable = FALSE;
    if (!gfx_pool_has_commands(gDisplayListHead, overlayCommands + MASTER_END_COMMANDS)) {
        sPauseBlend.latestInputBackgroundValid = FALSE;
        return FALSE;
    }
    update_input_display_buffers(enabled);
    if (!enabled || !sPauseBlend.historyValid || sPauseBlend.frame != gGlobalTimer || right == 0) {
        sPauseBlend.latestInputBackgroundValid = FALSE;
        return TRUE;
    }
    if (sInputDisplayBuffers == NULL
        || sInputDisplayBuffers->backgroundTop > input_display_background_top()) {
        sPauseBlend.latestInputBackgroundValid = FALSE;
        sPauseBlend.inputBackgroundUnavailable = TRUE;
        return TRUE;
    }
    if (sPauseBlend.latestInputBackgroundValid && sPauseBlend.inputBackgroundFrame == gGlobalTimer) {
        return TRUE;
    }

    s32 top = sInputDisplayBuffers->backgroundTop;
    s32 height = SCREEN_HEIGHT - top;
    s32 gapTop, gapBottom;
    input_display_background_gap(&gapTop, &gapBottom);
    s32 firstEnd = MIN(height, MAX(0, gapTop - top));
    s32 secondStart = MIN(height, MAX(0, gapBottom - top));
    s32 cached = sInputDisplayBuffers->backgroundCopyWidth == 0
                 || sInputDisplayBuffers->backgroundCopyWidth == right;
    s32 commands;
    if (cached) {
        s32 bandHeight = PAUSE_BLEND_STRIP_HEIGHT(right);
        // Target setup, cached setup call and framebuffer restoration surround the strips.
        commands = 6 + input_background_band_commands(0, firstEnd, height, bandHeight)
                   + input_background_band_commands(secondStart, height, height, bandHeight);
    } else {
        // The two ranges share one setup and pipe sync, plus four target commands.
        commands = PAUSE_BLEND_REGION_COMMANDS(right, firstEnd)
                   + PAUSE_BLEND_REGION_COMMANDS(right, height - secondStart)
                   - PAUSE_BLEND_REGION_COMMANDS(right, 0) + 4;
    }
    if (!gfx_pool_has_commands(gDisplayListHead, commands + overlayCommands + MASTER_END_COMMANDS)) {
        sPauseBlend.latestInputBackgroundValid = FALSE;
        return FALSE;
    }
#if FRAMEBUFFER_COUNT == 2
    target = 0;
#else
    // The three-framebuffer path keeps its source strip until framebuffer rotation saves it.
    target =
        1 - (sPauseBlend.active ? sPauseBlend.inputBlendSource : sPauseBlend.latestInputBackground);
#endif
    gDPPipeSync(gDisplayListHead++);
    gDPSetColorImage(gDisplayListHead++, G_IM_FMT_RGBA, G_IM_SIZ_16b, INPUT_DISPLAY_BACKGROUND_WIDTH,
                     sInputDisplayBuffers->backgrounds[target]);
    if (sInputDisplayBuffers->backgroundCopyWidth == 0) {
        prepare_input_background_copy(right);
    }
    if (cached) {
        Gfx *setup = sInputDisplayBuffers->backgroundCopy[sRenderingFramebuffer];
        gSPDisplayList(gDisplayListHead++, VIRTUAL_TO_PHYSICAL(setup));
        capture_input_background_band_region(setup, right, height, 0, firstEnd);
        capture_input_background_band_region(setup, right, height, secondStart, height);
        gDPPipeSync(gDisplayListHead++);
        gDPSetColorImage(gDisplayListHead++, G_IM_FMT_RGBA, G_IM_SIZ_16b, SCREEN_WIDTH,
                         gPhysicalFramebuffers[sRenderingFramebuffer]);
        gSPDisplayList(gDisplayListHead++, init_rdp);
    } else {
        // Preserve width changes without rewriting a list still owned by the RSP.
        const void *image = (const void *) (gPhysicalFramebuffers[sRenderingFramebuffer]
                                            + top * SCREEN_WIDTH * sizeof(u16));
        gDisplayListHead =
            pause_blend_draw_region_gap(gDisplayListHead, image, SCREEN_WIDTH, 0, right, 0,
                                        SCREEN_HEIGHT - top, TRUE, 255, firstEnd, secondStart);
        gDPSetColorImage(gDisplayListHead++, G_IM_FMT_RGBA, G_IM_SIZ_16b, SCREEN_WIDTH,
                         gPhysicalFramebuffers[sRenderingFramebuffer]);
        gSPDisplayList(gDisplayListHead++, init_rdp);
    }
    sPauseBlend.latestInputBackground = target;
    sPauseBlend.latestGapTop = gapTop;
    sPauseBlend.latestGapBottom = gapBottom;
    sPauseBlend.latestInputBackgroundWidth = right;
    sPauseBlend.inputBackgroundFrame = gGlobalTimer;
    sPauseBlend.latestInputBackgroundValid = TRUE;
    return TRUE;
}
#endif

void game_render_set_area_ready(s32 ready) {
#ifdef INPUT_DISPLAY
    sInputDisplayAreaReady = ready;
#endif
    if (!ready) {
        bzero(&sPauseBlend, sizeof(sPauseBlend));
        release_pause_image();
#ifdef INPUT_DISPLAY
        release_input_display_buffers();
#endif
    }
}

/**
 * End the master display list and initialize the graphics task structure for the next frame to be
 * rendered.
 */
void end_master_display_list(void) {
    if (gfx_pool_has_commands(gDisplayListHead, (gBorderHeight ? 7 : 5) + MASTER_END_COMMANDS)) {
        draw_screen_borders();
    }

#ifdef INPUT_DISPLAY
    if (!gCastleVoidFrame) {
        s32 overlayCommands = sPauseBlend.optionsVisible ? 0 : input_display_render_commands();
        if (capture_input_display_background(overlayCommands) && overlayCommands > 0) {
            render_input_display();
        }
    }
    if (sDebugOverlayDisplayList != NULL) {
        if (gfx_pool_has_commands(gDisplayListHead, 1 + MASTER_END_COMMANDS)) {
            gSPDisplayList(gDisplayListHead++, sDebugOverlayDisplayList);
        }
        sDebugOverlayDisplayList = NULL;
    }
#endif

    gDPFullSync(gDisplayListHead++);
    gSPEndDisplayList(gDisplayListHead++);

    finish_pause_screen_blend();
    finish_pause_world_native();
    create_gfx_task_structure();
}

#ifndef UNLOCK_FPS
// The previous update-to-submit interval predicts how much drawing work remains.
// Allow 12 ms of overlap and cap the response to a single unusually slow frame.
#define RENDER_OVERLAP_US 12000
#define RENDER_RESERVE_MAX_US 10000

static u32 sFrameRetraceTarget;
static u32 sRenderSampleStart;
static s32 sRenderSampleActive;
static s32 sRenderReserve;
static s32 sFrameRetraceTargetValid;

static u32 frame_retrace_sequence(void) {
    // The interrupt thread advances this independently of queued notifications.
    return *(volatile u32 *) &gNumVblanks;
}

static void frame_retrace_begin(void) {
    if (!sFrameRetraceTargetValid) {
        sFrameRetraceTarget = frame_retrace_sequence() + 2;
        sFrameRetraceTargetValid = TRUE;
    }
}

static void frame_retrace_wait_until(u32 target) {
    // A pending queue token may describe an old retrace; only the sequence is time.
    while ((s32) (frame_retrace_sequence() - target) < 0) {
        osRecvMesg(&gGameVblankQueue, &gMainReceivedMesg, OS_MESG_BLOCK);
    }
}

static void frame_retrace_finish(void) {
    u32 now = frame_retrace_sequence();
    // Keep the phase while on time. A missed target starts a fresh two-retrace
    // interval, avoiding bursts of catch-up game updates after long stalls.
    if ((s32) (now - sFrameRetraceTarget) > 0) {
        sFrameRetraceTarget = now;
    }
    sFrameRetraceTarget += 2;
}
#endif

s32 frame_retrace_ticks_remaining(u32 *sample) {
#ifdef UNLOCK_FPS
    (void) sample;
    return 0x7fffffff;
#else
    const u32 ticksPerRetrace = gPal50 ? OS_CPU_COUNTER / 50 : OS_CPU_COUNTER / 60;
    u32 sequence, start, now;
    if (!sFrameRetraceTargetValid) {
        return 0x7fffffff;
    }
    // Retry if the interrupt thread published a new retrace during the sample.
    do {
        sequence = frame_retrace_sequence();
        start = gLastVblankTick;
        now = osGetCount();
    } while (sequence != frame_retrace_sequence());
    // Subtract unsigned counters before interpreting overdue time as negative.
    u32 budget = (sFrameRetraceTarget - sequence) * ticksPerRetrace;
    *sample = now;
    return (s32) (budget - (now - start));
#endif
}

s32 frame_retrace_budget_low(s32 reserveTicks) {
#ifdef UNLOCK_FPS
    (void) reserveTicks;
    return FALSE;
#else
    u32 now;
    s32 remaining = frame_retrace_ticks_remaining(&now);
    if (remaining == 0x7fffffff) {
        return FALSE;
    }
    sRenderSampleStart = now;
    sRenderSampleActive = TRUE;
    if (sRenderReserve > reserveTicks) {
        reserveTicks = sRenderReserve;
    }
    return remaining < reserveTicks;
#endif
}

/**
 * Draw the bars that appear when the N64 is soft reset.
 */
void draw_reset_bars(void) {
#ifndef UNLOCK_FPS
    sFrameRetraceTargetValid = FALSE;
#endif
    s32 width, height;
    s32 fbNum;
    u64 *fbPtr;

    if (gResetTimer != 0 && gNmiResetBarsTimer < 15) {
        // Queue the VI change one step before the final rows go black.
        if (gNmiResetBarsTimer == 13) {
            osViSetSpecialFeatures(OS_VI_GAMMA_DITHER_OFF);
        }
        if (video_low_latency_enabled() || (gEmulator & INSTANT_INPUT_WHITELIST)) {
            fbNum = sRenderedFramebuffer;
        } else if (sRenderedFramebuffer == 0) {
            fbNum = FRAMEBUFFER_COUNT - 1;
        } else {
            fbNum = sRenderedFramebuffer - 1;
        }

        fbPtr = (u64 *) PHYSICAL_TO_VIRTUAL(gPhysicalFramebuffers[fbNum]);
        fbPtr += gNmiResetBarsTimer++ * (SCREEN_WIDTH / 4);

        for (width = 0; width < ((SCREEN_HEIGHT / 16) + 1); width++) {
            for (height = 0; height < (SCREEN_WIDTH / 4); height++) {
                *fbPtr++ = 0;
            }
            fbPtr += ((SCREEN_WIDTH / 4) * 14);
        }
    }

    osWritebackDCacheAll();
    osRecvMesg(&gGameVblankQueue, &gMainReceivedMesg, OS_MESG_BLOCK);
    osRecvMesg(&gGameVblankQueue, &gMainReceivedMesg, OS_MESG_BLOCK);
}

#define VIDEO_PROBE_X (SCREEN_WIDTH / 2)
#define VIDEO_PROBE_Y (SCREEN_HEIGHT / 2)
#define VIDEO_PROBE_OFFSET (VIDEO_PROBE_Y * SCREEN_WIDTH + VIDEO_PROBE_X)
#define VIDEO_PROBE_FILL 0xffe8fff0u
#define VIDEO_PROBE_CLEAR GPACK_ZDZ(G_MAXFBZ, 0)

static s32 probe_project64_video(void) {
    return (gEmulator & (EMU_PROJECT64_3 | EMU_PROJECT64_4)) && gProject64Edition == PROJECT64_STANDARD
           && !gBootedFromSoftReset
           && !(gSystemCapabilities & (SUPPORTS_SOFTWARE_FRAMEBUFFER | FRAMEBUFFER_EMULATION_DISABLED));
}

// Project64 Video's framebuffer pass remembers which color images were bound
// as depth. With it off, rdp_fillrect only mirrors the first fill to RDRAM.
// The fill target stays on Z throughout. The spare buffer is never drawn to.
static void draw_project64_video_probe(void) {
    for (s32 i = 0; i < 4; i++) {
        gZBuffer[VIDEO_PROBE_OFFSET + i] = 0;
    }
    gDPPipeSync(gDisplayListHead++);
    gDPSetCycleType(gDisplayListHead++, G_CYC_FILL);
    gDPSetColorImage(gDisplayListHead++, G_IM_FMT_RGBA, G_IM_SIZ_16b, SCREEN_WIDTH, gPhysicalZBuffer);
    gDPSetFillColor(gDisplayListHead++, VIDEO_PROBE_FILL);
    gDPFillRectangle(gDisplayListHead++, VIDEO_PROBE_X, VIDEO_PROBE_Y, VIDEO_PROBE_X + 3,
                     VIDEO_PROBE_Y);
    gDPPipeSync(gDisplayListHead++);
    gDPSetDepthImage(gDisplayListHead++, gPhysicalFramebuffers[1]);
    gDPSetFillColor(gDisplayListHead++, (u32) VIDEO_PROBE_CLEAR << 16 | VIDEO_PROBE_CLEAR);
    gDPFillRectangle(gDisplayListHead++, VIDEO_PROBE_X, VIDEO_PROBE_Y, VIDEO_PROBE_X + 3,
                     VIDEO_PROBE_Y);
    gDPPipeSync(gDisplayListHead++);
    gDPSetDepthImage(gDisplayListHead++, gPhysicalZBuffer);
    select_framebuffer();
}

// Sample inside the scissor. Keep the original offset 13 alignment since
// offset 12 failed on some GLideN64 versions. Use nearly black markers.
static const struct {
    s32 offset;
    RGBA16 marker;
} sStartupSamples[] = {
    { (SCREEN_HEIGHT / 4) * SCREEN_WIDTH + SCREEN_WIDTH / 4 + 13, 0x0801 },
    { (SCREEN_HEIGHT / 2) * SCREEN_WIDTH + SCREEN_WIDTH / 2 + 13, 0x0041 },
    { (3 * SCREEN_HEIGHT / 4) * SCREEN_WIDTH + 3 * SCREEN_WIDTH / 4 + 13, 0x0003 },
};

// Project64 keeps the same render target throughout startup. Read uncached so
// a stale CPU cache line cannot hide a clear or a later write during the logo.
u32 sample_startup_framebuffer(void) {
    const s32 probeDepth = gEmulator & EMU_PROJECT64;
    RGBA16 *buffer = gFramebuffers[sRenderingFramebuffer];
    const volatile RGBA16 *pixels = (const volatile RGBA16 *) K0_TO_K1(buffer);
    const volatile u16 *depth = (const volatile u16 *) K0_TO_K1(gZBuffer);
    s32 cleared = 0;
    s32 unchanged = 0;
    for (s32 i = 0; i < ARRAY_COUNT(sStartupSamples); i++) {
        RGBA16 pixel = pixels[sStartupSamples[i].offset];
        cleared += (pixel >> 1) == 0; // Accept black with either RGBA16 alpha bit.
        // A depth write rules out an unchanged pair but cannot prove color readback.
        unchanged += pixel == sStartupSamples[i].marker
                     && (!probeDepth || depth[sStartupSamples[i].offset] == sStartupSamples[i].marker);
    }
    if (cleared == ARRAY_COUNT(sStartupSamples)) {
        return SUPPORTS_SOFTWARE_FRAMEBUFFER;
    }
    return unchanged == ARRAY_COUNT(sStartupSamples) ? FRAMEBUFFER_CLEAR_UNOBSERVED : 0;
}

// Only valid immediately after the startup task. "Read every frame" can copy
// back a black color image independently of Project64 Video's emulation switch.
static s32 project64_video_missed_clear(void) {
    const volatile u16 *depth = (const volatile u16 *) K0_TO_K1(gZBuffer);
    for (s32 i = 0; i < ARRAY_COUNT(sStartupSamples); i++) {
        if (depth[sStartupSamples[i].offset] != VIDEO_PROBE_CLEAR) {
            return FALSE;
        }
    }
    const volatile u16 *pixels = depth + VIDEO_PROBE_OFFSET;
    return pixels[0] == VIDEO_PROBE_FILL >> 16 && pixels[1] == (u16) VIDEO_PROBE_FILL
           && pixels[2] == VIDEO_PROBE_FILL >> 16 && pixels[3] == (u16) VIDEO_PROBE_FILL;
}

// Probe the existing black startup clear only when the emulator supplied no answer.
// A plugin can render correctly without copying its color buffer back to RDRAM.
static void submit_initial_frame(void) {
    if (gSystemCapabilities & (SUPPORTS_SOFTWARE_FRAMEBUFFER | FRAMEBUFFER_EMULATION_DISABLED)) {
        exec_display_list(&gGfxPool->spTask);
        return;
    }

    // GLideN64 with Copy from RDRAM enabled can skip color writes but still
    // mirror the depth clear. Test both in the same startup task on Project64.
    RGBA16 *buffer = gFramebuffers[sRenderingFramebuffer];
    for (s32 i = 0; i < ARRAY_COUNT(sStartupSamples); i++) {
        buffer[sStartupSamples[i].offset] = sStartupSamples[i].marker;
        if (gEmulator & EMU_PROJECT64) {
            gZBuffer[sStartupSamples[i].offset] = sStartupSamples[i].marker;
        }
    }

    exec_display_list(&gGfxPool->spTask);
    wait_for_graphics_task();
    if (probe_project64_video() && project64_video_missed_clear()) {
        gSystemCapabilities |= PROJECT64_VIDEO_FB_DISABLED;
    } else {
        gSystemCapabilities |= sample_startup_framebuffer();
    }
}

/**
 * Initial settings for the first rendered frame.
 */
void render_init(void) {
    gGfxPool = &gGfxPools[0];
    set_segment_base_addr(SEGMENT_RENDER, gGfxPool->buffer);
    gGfxSPTask = &gGfxPool->spTask;
    gDisplayListHead = gGfxPool->buffer;
    gGfxPoolEnd = (u8 *) (gGfxPool->buffer + GFX_POOL_SIZE);
    init_rcp(CLEAR_ZBUFFER);
    if (probe_project64_video()) {
        draw_project64_video_probe();
    }
    clear_framebuffer(0);
    end_master_display_list();

    submit_initial_frame();

    // Skip incrementing the initial framebuffer index on certain emulators so that they display
    // immediately as the Gfx task finishes This will break accurate emulators, so only enable on
    // Project64, Parallel Launcher and Mupen.
    if (!(gEmulator & INSTANT_INPUT_WHITELIST)) {
        sRenderingFramebuffer++;
    }
    gGlobalTimer++;
}

/**
 * Selects the location of the F3D output buffer (gDisplayListHead).
 */
void select_gfx_pool(void) {
    gGfxPool = &gGfxPools[gGlobalTimer % ARRAY_COUNT(gGfxPools)];
    set_segment_base_addr(SEGMENT_RENDER, gGfxPool->buffer);
    gGfxSPTask = &gGfxPool->spTask;
    gDisplayListHead = gGfxPool->buffer;
    gGfxPoolEnd = (u8 *) (gGfxPool->buffer + GFX_POOL_SIZE);
}

void wait_for_graphics_task(void) {
    OSMesg message;
    osRecvMesg(&gGfxVblankQueue, &message, OS_MESG_BLOCK);
    osSendMesg(&gGfxVblankQueue, message, OS_MESG_BLOCK);
}

/**
 * This function:
 * - Sends the current master display list out to be rendered.
 * - Legacy paths select the old framebuffer here; low-latency frames publish on DP completion.
 * - Paces locked gameplay against two-retrace VI deadlines.
 * - Selects which framebuffer will be rendered and displayed to next time.
 */
void display_and_vsync(void) {
    JRB_TRACE(JRB_TRACE_EVENT_WAIT, gJrbTraceWait, 0);
    osRecvMesg(&gGfxVblankQueue, &gMainReceivedMesg, OS_MESG_BLOCK);
    if (gGoddardVblankCallback != NULL) {
        gGoddardVblankCallback();
        gGoddardVblankCallback = NULL;
    }
    if (!(gEmulator & INSTANT_INPUT_WHITELIST)) {
        // DP completion releases rendering ownership. A retrace releases VI ownership.
        while (framebuffer_in_use_by_vi(sRenderingFramebuffer)) {
            if (reset_pending()) {
                return;
            }
            osRecvMesg(&gGameVblankQueue, &gMainReceivedMesg, OS_MESG_BLOCK);
        }
    }
#ifndef UNLOCK_FPS
    if (sRenderSampleActive) {
        u32 elapsed = osGetCount() - sRenderSampleStart;
        s32 estimate = (s32) (elapsed - (u32) OS_USEC_TO_CYCLES(RENDER_OVERLAP_US));
        sRenderReserve = MIN(estimate, (s32) OS_USEC_TO_CYCLES(RENDER_RESERVE_MAX_US));
        sRenderSampleActive = FALSE;
    } else {
        sRenderReserve = 0;
    }
#endif
    JRB_TRACE(JRB_TRACE_EVENT_SUBMIT, gJrbTraceSubmit, (uintptr_t) &gGfxPool->spTask);
    exec_display_list(&gGfxPool->spTask);
#ifndef UNLOCK_FPS
    frame_retrace_wait_until(sFrameRetraceTarget - 1);
#endif
    if (!video_low_latency_enabled()) {
        queue_framebuffer(sRenderedFramebuffer);
    }
#ifndef UNLOCK_FPS
    frame_retrace_wait_until(sFrameRetraceTarget);
    JRB_TRACE(JRB_TRACE_EVENT_END, gJrbTraceEnd, sFrameRetraceTarget);
    frame_retrace_finish();
#endif
    // Skip swapping buffers on some inaccurate emulators so that they display immediately as the Gfx
    // task finishes
    if (!(gEmulator & INSTANT_INPUT_WHITELIST)) {
        if (!video_low_latency_enabled() && ++sRenderedFramebuffer == FRAMEBUFFER_COUNT) {
            sRenderedFramebuffer = 0;
        }
        if (++sRenderingFramebuffer == FRAMEBUFFER_COUNT) {
            sRenderingFramebuffer = 0;
        }
    }
    gGlobalTimer++;
}

#if !defined(DISABLE_DEMO) && defined(KEEP_MARIO_HEAD)
// this function records distinct inputs over a 255-frame interval to RAM locations and was likely
// used to record the demo sequences seen in the final game. This function is unused.
UNUSED static void record_demo(void) {
    // record the player's button mask and current rawStickX and rawStickY.
    u8 buttonMask =
        ((gPlayer1Controller->buttonDown & (A_BUTTON | B_BUTTON | Z_TRIG | START_BUTTON)) >> 8)
        | (gPlayer1Controller->buttonDown & (U_CBUTTONS | D_CBUTTONS | L_CBUTTONS | R_CBUTTONS));
    s8 rawStickX = gPlayer1Controller->rawStickX;
    s8 rawStickY = gPlayer1Controller->rawStickY;

    // If the stick is in deadzone, set its value to 0 to
    // nullify the effects. We do not record deadzone inputs.
    if (rawStickX > -8 && rawStickX < 8) {
        rawStickX = 0;
    }

    if (rawStickY > -8 && rawStickY < 8) {
        rawStickY = 0;
    }

    // Rrecord the distinct input and timer so long as they are unique.
    // If the timer hits 0xFF, reset the timer for the next demo input.
    if (gRecordedDemoInput.timer == 0xFF || buttonMask != gRecordedDemoInput.buttonMask
        || rawStickX != gRecordedDemoInput.rawStickX || rawStickY != gRecordedDemoInput.rawStickY) {
        gRecordedDemoInput.timer = 0;
        gRecordedDemoInput.buttonMask = buttonMask;
        gRecordedDemoInput.rawStickX = rawStickX;
        gRecordedDemoInput.rawStickY = rawStickY;
    }
    gRecordedDemoInput.timer++;
}

/**
 * If a demo sequence exists, this will run the demo input list until it is complete.
 */
void run_demo_inputs(void) {
    // A completed poll can leave no physical pad selected outside attract demos.
    if (gPlayer1Controller->controllerData == NULL) {
        return;
    }

    // Eliminate the unused bits.
    gPlayer1Controller->controllerData->button &= VALID_BUTTONS;

    // Check if a demo inputs list exists and if so,
    // run the active demo input list.
    if (gCurrDemoInput != NULL) {
        // The timer variable being 0 at the current input means the demo is over.
        // Set the button to the END_DEMO mask to end the demo.
        if (gCurrDemoInput->timer == 0) {
            gPlayer1Controller->controllerData->stick_x = 0;
            gPlayer1Controller->controllerData->stick_y = 0;
            gPlayer1Controller->controllerData->button = END_DEMO;
        } else {
            // Backup the start button if it is pressed, since we don't want the
            // demo input to override the mask where start may have been pressed.
            u16 startPushed = (gPlayer1Controller->controllerData->button & START_BUTTON);

            // Perform the demo inputs by assigning the current button mask and the stick inputs.
            gPlayer1Controller->controllerData->stick_x = gCurrDemoInput->rawStickX;
            gPlayer1Controller->controllerData->stick_y = gCurrDemoInput->rawStickY;

            // To assign the demo input, the button information is stored in
            // an 8-bit mask rather than a 16-bit mask. this is because only
            // A, B, Z, Start, and the C-Buttons are used in a demo, as bits
            // in that order. In order to assign the mask, we need to take the
            // upper 4 bits (A, B, Z, and Start) and shift then left by 8 to
            // match the correct input mask. We then add this to the masked
            // lower 4 bits to get the correct button mask.
            gPlayer1Controller->controllerData->button =
                ((gCurrDemoInput->buttonMask & 0xF0) << 8) + ((gCurrDemoInput->buttonMask & 0xF));

            // If start was pushed, put it into the demo sequence being input to end the demo.
            gPlayer1Controller->controllerData->button |= startPushed;

            // Run the current demo input's timer down. if it hits 0, advance the demo input list.
            if (--gCurrDemoInput->timer == 0) {
                gCurrDemoInput++;
            }
        }
    }
}

#endif

/**
 * Take the updated controller struct and calculate the new x, y, and distance floats.
 */
void adjust_analog_stick_range(struct Controller *controller, s32 deadzone, s32 fullInput) {
    f32 range = fullInput - deadzone;
    // Reset the controller's x and y floats.
    controller->stickX = 0;
    controller->stickY = 0;

    // Subtract the inner deadzone independently on each axis.
    if (controller->rawStickX < -deadzone) {
        controller->stickX = controller->rawStickX + deadzone;
    }

    if (controller->rawStickX > deadzone) {
        controller->stickX = controller->rawStickX - deadzone;
    }

    if (controller->rawStickY < -deadzone) {
        controller->stickY = controller->rawStickY + deadzone;
    }

    if (controller->rawStickY > deadzone) {
        controller->stickY = controller->rawStickY - deadzone;
    }

    // Calculate f32 magnitude from the center by vector length.
    controller->stickMag =
        sqrtf(controller->stickX * controller->stickX + controller->stickY * controller->stickY);

    if (controller->stickMag >= range) {
        f32 scale = 64.0f / controller->stickMag;
        controller->stickX *= scale;
        controller->stickY *= scale;
        controller->stickMag = 64.0f;
    } else if (range != 64.0f) {
        f32 scale = 64.0f / range;
        controller->stickX *= scale;
        controller->stickY *= scale;
        controller->stickMag *= scale;
    }
}

// Demo playback keeps the original 64-unit range above the deadzone.
void adjust_analog_stick(struct Controller *controller) {
    s32 deadzone =
        game_options_get(GO_KEYBOARD_MODE) ? KEYBOARD_STICK_DEADZONE : game_options_get(GO_DEADZONE);
    adjust_analog_stick_range(controller, deadzone, deadzone + 64);
}

/**
 * Update the controller struct with available inputs if present.
 */
static s32 refresh_controller_types(void) {
    // Query infrequently, after the previous read completed and with rumble ownership held.
    if (gGlobalTimer % 30 != 0) {
        return TRUE;
    }
    if (gControllerBits == (1 << MAXCONTROLLERS) - 1) {
        // A pad read can detect the last hot-plug before its status has been refreshed.
        s32 port = 0;
        while (port < MAXCONTROLLERS && gControllerStatuses[port].error == 0) {
            port++;
        }
        if (port == MAXCONTROLLERS) {
            return TRUE;
        }
    }
    if (osContStartQueryEx(&gSIEventMesgQueue) != 0) {
        return FALSE;
    }
    osRecvMesg(&gSIEventMesgQueue, &gMainReceivedMesg, OS_MESG_BLOCK);
    osContGetQuery(gControllerStatuses);
    return TRUE;
}

void read_controller_inputs(s32 threadID) {
    if (threadID == THREAD_5_GAME_LOOP) {
        osRecvMesg(&gSIEventMesgQueue, &gMainReceivedMesg, OS_MESG_BLOCK);
        if (reset_pending()) {
            // The DMA completed, so release ownership without consuming its input.
            release_rumble_pak_control();
            return;
        }
    }
    osContGetReadDataEx(gControllerPads);
    release_rumble_pak_control();
    s32 menuInput = threadID != THREAD_5_GAME_LOOP || sCurrPlayMode != PLAY_MODE_NORMAL
                    || gCurrLevelNum == LEVEL_UNKNOWN_1 || game_options_active_file() < 0
                    || get_dialog_id() != DIALOG_NONE || gMarioObject == NULL;
    if (threadID == THREAD_5_GAME_LOOP && sCurrPlayMode == PLAY_MODE_PAUSED) {
        menuInput |= GAME_OPTIONS_INPUT_PAUSE;
    }
    // Preserve held A through the star exit, not just after its save prompt opens.
    s32 starSaveInput = sDelayedWarpOp == WARP_OP_STAR_EXIT
                        || gMenuMode == MENU_MODE_RENDER_COURSE_COMPLETE_SCREEN
                        || (gMarioState != NULL
                            && (gMarioState->action == ACT_EXIT_AIRBORNE
                                || gMarioState->action == ACT_FALLING_EXIT_AIRBORNE
                                || gMarioState->action == ACT_SPECIAL_EXIT_AIRBORNE
                                || gMarioState->action == ACT_EXIT_LAND_SAVE_DIALOG));
    s32 starDoorInput = gMarioState != NULL
                        && (gMarioState->action == ACT_UNLOCKING_STAR_DOOR
                            || (gMarioState->action == ACT_READING_AUTOMATIC_DIALOG
                                && gMarioState->prevAction == ACT_UNLOCKING_STAR_DOOR));
    if (get_dialog_id() != DIALOG_NONE || starSaveInput || starDoorInput) {
        menuInput |= GAME_OPTIONS_INPUT_DIALOGUE;
    }
    game_options_input_select(menuInput, gCurrDemoInput != NULL);
#ifdef INPUT_DISPLAY
    struct Controller displayedController = { 0 };
    s32 keyboardMode = threadID == THREAD_5_GAME_LOOP && game_options_get(GO_KEYBOARD_MODE);
    s32 displayDemo = gCurrDemoInput != NULL;
    if (threadID == THREAD_5_GAME_LOOP) {
        const OSContPadEx *pad = gPlayer1Controller->controllerData;

        // Capture physical input before attract demos or gameplay remaps can replace it.
        if (pad != NULL && pad->errno == 0) {
            displayedController.rawStickX = pad->stick_x;
            displayedController.rawStickY = pad->stick_y;
            displayedController.buttonDown = pad->button;
            if (displayDemo) {
                s32 deadzone = keyboardMode ? KEYBOARD_STICK_DEADZONE : game_options_get(GO_DEADZONE);
                s32 fullInput =
                    keyboardMode ? KEYBOARD_STICK_FULL_INPUT : game_options_get(GO_MOVEMENT_FULL_INPUT);
                adjust_analog_stick_range(&displayedController, deadzone, fullInput);
            }
        }
    }
#endif
#if !defined(DISABLE_DEMO) && defined(KEEP_MARIO_HEAD)
    run_demo_inputs();
#endif

    s32 debugFly = gMarioState != NULL && gMarioState->action == ACT_DEBUG_FREE_MOVE;
    // Filter camera bindings through painting fades without changing button carry into menus.
    if (threadID == THREAD_5_GAME_LOOP
        && (sCurrPlayMode == PLAY_MODE_CHANGE_LEVEL || sCurrPlayMode == PLAY_MODE_CHANGE_AREA)) {
        menuInput |= GAME_OPTIONS_INPUT_WARP;
    }
    game_options_input_read(menuInput | (debugFly ? GAME_OPTIONS_INPUT_DEBUG_FLY : 0),
                            gCurrDemoInput != NULL);
#ifdef INPUT_DISPLAY
    if (threadID == THREAD_5_GAME_LOOP && !reset_pending()) {
        if (!displayDemo) {
            displayedController.buttonDown =
                game_options_input_display_buttons(displayedController.buttonDown);
            displayedController.rawStickX = gPlayer1Controller->rawStickX;
            displayedController.rawStickY = gPlayer1Controller->rawStickY;
            displayedController.stickX = gPlayer1Controller->stickX;
            displayedController.stickY = gPlayer1Controller->stickY;
            displayedController.stickMag = gPlayer1Controller->stickMag;
        }
        input_display_update(&displayedController);
    }
#endif
}

/**
 * @brief Links a controller struct to the appropriate status and pad.
 *
 * @param[out] controller The controller to link.
 * @param[in ] port The port to get the data from.
 */
static void assign_controller_data_to_port(struct Controller *controller, int port) {
    controller->statusData = &gControllerStatuses[port];
    controller->controllerData = &gControllerPads[port];
    controller->port = port;
}

/**
 * Initialize the controller structs to point at the OSCont information.
 */
void init_controllers(void) {
    int port, cont = 0;

    // Set controller 1 to point to the set of status/pads for input 1 and
    // init the controllers.
    assign_controller_data_to_port(&gControllers[0], 0);
    osContInit(&gSIEventMesgQueue, &gControllerBits, gControllerStatuses);

#ifdef SRAM
    gSramProbe = nuPiInitSram();
#endif

    // Loop over the 4 ports and link the controller structs to the appropriate status and pad.
    for (port = 0; port < MAXCONTROLLERS; port++) {
        if (cont >= MAX_NUM_PLAYERS) {
            break;
        }

        // Is controller plugged in?
        if (gControllerBits & (1 << port)) {
            // The game allows you to have just 1 controller plugged
            // into any port in order to play the game. this was probably
            // so if any of the ports didn't work, you can have controllers
            // plugged into any of them and it will work.
            assign_controller_data_to_port(&gControllers[cont], port);

            cont++;
        }
    }

#if (MAX_NUM_PLAYERS >= 2)
    //! Some flashcarts (eg. ED64p) don't let you start a ROM with a GameCube controller in port 1,
    //   so if port 1 is an N64 controller and port 2 is a GC controller, swap them.
    if ((gEmulator & EMU_CONSOLE) && ((gControllerBits & 0b11) == 0b11)
        && // Only swap if the first two ports both have controllers plugged in.
        ((gControllerStatuses[0].type & CONT_CONSOLE_MASK) == CONT_CONSOLE_N64)
        && // If the 1st port's controller is N64.
        ((gControllerStatuses[1].type & CONT_CONSOLE_MASK)
         == CONT_CONSOLE_GCN) // If the 2nd port's controller is GCN.
    ) {
        struct Controller temp = gControllers[0];
        gControllers[0] = gControllers[1];
        gControllers[1] = temp;
    }
#endif

    // Read all ports so unplug/replug and explicit port selection can recover.
    osContSetCh(MAXCONTROLLERS);
    game_options_input_init();
}

// Game thread core
// ----------------------------------------------------------------------------------------------------

/**
 * Setup main segments and framebuffers.
 */
void setup_game_memory(void) {
    mario_character_init();
    // Setup general Segment 0
    set_segment_base_addr(SEGMENT_MAIN, (void *) RAM_START);
    // Create Mesg Queues
    osCreateMesgQueue(&gGfxVblankQueue, gGfxMesgBuf, ARRAY_COUNT(gGfxMesgBuf));
    osCreateMesgQueue(&gGameVblankQueue, gGameMesgBuf, ARRAY_COUNT(gGameMesgBuf));
    // Setup z buffer and framebuffer
    gPhysicalZBuffer = VIRTUAL_TO_PHYSICAL(gZBuffer);
    for (s32 index = 0; index < FRAMEBUFFER_COUNT; index++) {
        gPhysicalFramebuffers[index] = VIRTUAL_TO_PHYSICAL(gFramebuffers[index]);
    }
    // Setup Mario Animations
    gMarioAnimsMemAlloc = main_pool_alloc(MARIO_ANIMS_POOL_SIZE, MEMORY_POOL_LEFT);
    if (gMarioAnimsMemAlloc == NULL) {
        main_pool_report_exhaustion("Load Mario animations", MARIO_ANIMS_POOL_SIZE);
    }
    set_segment_base_addr(SEGMENT_MARIO_ANIMS, (void *) gMarioAnimsMemAlloc);
    setup_dma_table_list(&gMarioAnimsBuf, gMarioAnims, gMarioAnimsMemAlloc);
#ifdef PUPPYPRINT_DEBUG
    set_segment_memory_printout(SEGMENT_MARIO_ANIMS, MARIO_ANIMS_POOL_SIZE);
    set_segment_memory_printout(SEGMENT_DEMO_INPUTS, DEMO_INPUTS_POOL_SIZE);
#endif
    // Setup Demo Inputs List
    gDemoInputsMemAlloc = main_pool_alloc(DEMO_INPUTS_POOL_SIZE, MEMORY_POOL_LEFT);
    if (gDemoInputsMemAlloc == NULL) {
        main_pool_report_exhaustion("Load demo input buffer", DEMO_INPUTS_POOL_SIZE);
    }
    set_segment_base_addr(SEGMENT_DEMO_INPUTS, (void *) gDemoInputsMemAlloc);
    setup_dma_table_list(&gDemoInputsBuf, gDemoInputs, gDemoInputsMemAlloc);
    // Setup Level Script Entry
    load_segment(SEGMENT_LEVEL_ENTRY, _entrySegmentRomStart, _entrySegmentRomEnd, MEMORY_POOL_LEFT,
                 NULL, NULL);
    // Setup Segment 2 (Fonts, Text, etc)
    load_segment_decompress(SEGMENT_SEGMENT2, _segment2_mio0SegmentRomStart,
                            _segment2_mio0SegmentRomEnd);
}

/**
 * Main game loop thread. Runs forever as long as the game continues.
 */
void thread5_game_loop(UNUSED void *arg) {
    setup_game_memory();
    init_rumble_pak_scheduler_queue();
    init_controllers();
    create_thread_6();
    save_file_load_all();

    set_vblank_handler(2, &gGameVblankHandler, &gGameVblankQueue, (OSMesg) 1);

    // Point address to the entry point into the level script data.
    struct LevelCommand *addr = segmented_to_virtual(level_script_entry);

    play_music(SEQ_PLAYER_SFX, SEQUENCE_ARGS(0, SEQ_SOUND_PLAYER), 0);
    set_sound_mode(save_file_get_sound_mode());
#ifdef REONUCAM
    gReonucamState.speed = REONUCAM_DEFAULT_SPEED;
#endif
#ifdef WIDE
    gConfig.widescreen = save_file_get_widescreen_mode();
#endif
    render_init();

    while (TRUE) {
        profiler_frame_setup();
        // If the reset timer is active, run the process to reset the game.
        if (gResetTimer != 0) {
            draw_reset_bars();
            continue;
        }
#ifdef PUPPYPRINT_DEBUG
        bzero(&gPuppyCallCounter, sizeof(gPuppyCallCounter));
#endif
#ifndef UNLOCK_FPS
        frame_retrace_begin();
        JRB_TRACE(JRB_TRACE_EVENT_START, gJrbTraceStart, sFrameRetraceTarget);
#endif
        audio_game_loop_tick();
        select_gfx_pool();
        // Sample after frame setup so gameplay uses the freshest available input.
        block_until_rumble_pak_free();
        if (reset_pending() || !refresh_controller_types()
            || osContStartReadDataEx(&gSIEventMesgQueue) != 0) {
            release_rumble_pak_control();
            continue;
        }

        read_controller_inputs(THREAD_5_GAME_LOOP);
        if (reset_pending()) {
            continue;
        }
#ifndef RNG_SEED
        if (!sRngStarted && gCurrDemoInput == NULL && gPlayer1Controller->buttonPressed) {
            sInputTiming = (sInputTiming * 33u) ^ osGetCount() ^ gPlayer1Controller->buttonPressed;
        }
#endif
#if GCC_PROFILE
        if (gGccProfileDumpState == 1
            || ((gPlayer1Controller->buttonDown & (L_TRIG | R_TRIG)) == (L_TRIG | R_TRIG)
                && (gPlayer1Controller->buttonPressed & START_BUTTON))) {
            gcc_profile_dump();
        }
#endif
        profiler_update(PROFILER_TIME_CONTROLLERS, 0);
        profiler_collision_reset();
        game_options_runtime_update();
        if (gCastleClock.broken) {
            gCastleClock.blocked = game_options_secrets_blocked();
        }
#ifdef PUPPYPRINT_DEBUG
        puppyprint_debug_update();
#endif
        if (!update_boot_video_prompt()) {
            addr = level_script_execute(addr);
        }
        profiler_collision_completed();
#if !defined(PUPPYPRINT_DEBUG) && defined(VISUAL_DEBUG)
        debug_box_input();
#endif
#ifdef PUPPYPRINT_DEBUG
        puppyprint_profiler_process();
#endif

        display_and_vsync();
#ifdef VANILLA_DEBUG
        // when debug info is enabled, print the "BUF %d" information.
        if (gShowDebugText) {
            // subtract the end of the gfx pool with the display list to obtain the
            // amount of free space remaining.
            print_text_fmt_int(180, 20, "BUF %d", gGfxPoolEnd - (u8 *) gDisplayListHead);
        }
#endif
    }
}
