#include "emutest.h"

#include <PR/os_internal_reg.h>
#include <PR/os_internal_si.h>
#include <PR/os_message.h>
#include <PR/os_pi.h>
#include <PR/R4300.h>
#include <ultra64.h>
#include <string.h>
#include "emutest_vc.h"
#include "float.h"

#ifdef LIBPL
#include "lib/libpl/libpl-emu.h"
#include "lib/libpl/libpl-internal.h"
#endif

extern OSMesgQueue gSIEventMesgQueue;
extern u8 __osContPifRam[];
extern u8 __osContLastCmd;
extern void __osSiGetAccess(void);
extern void __osSiRelAccess(void);
extern void __osPiGetAccess(void);
extern void __osPiRelAccess(void);

u8 gEmulator = EMU_CONSOLE;
u8 gProject64Edition = PROJECT64_UNIDENTIFIED;
u32 gSystemCapabilities = 0;
u16 gGraphicsPlugin = 0;

// Only after the Project64 3.x signature. Stock 3.0.1 echoes the address in
// both halves. Luna 3.7.3 routes this range to its SummerCart register handler.
// Check a neighboring domain for a normal echo. Never change the cart state.
static u8 detect_project64_3_edition(void) {
    u32 control, id, data;
    if (osPiReadIo(0x1fe0000cu, &control) != 0 || control != 0x000c000cu
        || osPiReadIo(0x1fff000cu, &id) != 0 || osPiReadIo(0x1fff0004u, &data) != 0) {
        return PROJECT64_UNIDENTIFIED;
    }
    if (id == 0x000c000cu && data == 0x00040004u) {
        return PROJECT64_STANDARD;
    }
    // The locked registers read as zero. An already active SC64 reports "SCv2".
    if ((id == 0 && data == 0) || id == 0x53437632u) {
        return PROJECT64_LUNA;
    }
    return PROJECT64_UNIDENTIFIED;
}

static u32 get_legacy_pj64_version(void) {
    // Instead of implementing this PIF command correctly, PJ64 versions prior to 3.0 just have
    // a set of hardcoded values for some requests. At least one of these hardcoded values has a
    // typo in it, making it give an incorrect result.
    __osSiGetAccess();
    u32 *pifRam32 = (u32 *) __osContPifRam;
    for (s32 i = 0; i < 15; i++) {
        pifRam32[i] = 0;
    }
    pifRam32[15] = 2;

    const u8 cicTest[] = { 0x0F, 0x0F, 0xEC, 0x3C, 0xB6, 0x76, 0xB8, 0x1D, 0xBB,
                           0x8F, 0x6B, 0x3A, 0x80, 0xEC, 0xED, 0xEA, 0x5B };

    memcpy(&__osContPifRam[46], cicTest, sizeof(cicTest));

    if (__osSiRawStartDma(OS_WRITE, __osContPifRam) != 0) {
        __osSiRelAccess();
        return EMU_OTHER;
    }
    osRecvMesg(&gSIEventMesgQueue, NULL, OS_MESG_BLOCK);
    __osContLastCmd = 254;

    if (__osSiRawStartDma(OS_READ, __osContPifRam) != 0) {
        __osSiRelAccess();
        return EMU_OTHER;
    }
    osRecvMesg(&gSIEventMesgQueue, NULL, OS_MESG_BLOCK);
    const u8 pifCheck = __osContPifRam[54];
    __osSiRelAccess();

    return pifCheck == 0xB0 ? EMU_PROJECT64_1_OR_2 : EMU_PROJECT64_3;
}

static u8 check_cache_emulation(void) {
    // An interrupt could evict the cache line between the cached and uncached accesses.
    u32 saved = __osDisableInt();
    volatile u8 cachedValue = 1;
    // Bypass the data cache. A cached read should still see 1.
    *(volatile u8 *) K0_TO_K1(&cachedValue) = 0;
    const u8 cacheEmulated = cachedValue;
    __osRestoreInt(saved);
    return cacheEmulated;
}

// libpl is a core extension. Its presence alone does not identify the frontend.
// Command 4 returns a plugin ID and capability bits even without launcher services.
static void detect_graphics_plugin(void) {
#ifdef LIBPL
    // libpl_get_graphics_plugin drops the length. Reject truncated replies before
    // treating a missing capability bit as an explicit negative.
    const libpl_response *response = libpl_query_basic(4);
    if (response->status || response->payload_size < sizeof(lpl_plugin_info)) {
        return;
    }
    const lpl_plugin_info *info = (const lpl_plugin_info *) response->payload;
    gGraphicsPlugin = info->plugin_id;
    const u16 framebufferEnabled = info->capabilities & LPL_FRAMEBUFFER_EMULATION;
#else
    // Match libpl_query_basic's two halfword writes, payload size first.
    volatile u16 *port = (volatile u16 *) 0xbffb0000u;
    port[1] = 0;
    port[0] = 4;
    if (port[0] != 0 || port[1] < 4) {
        return;
    }
    gGraphicsPlugin = port[2];
    const u16 framebufferEnabled = port[3] & 0x0002; // LPL_FRAMEBUFFER_EMULATION
#endif
    if (framebufferEnabled) {
        gSystemCapabilities |= SUPPORTS_SOFTWARE_FRAMEBUFFER;
    } else if (gGraphicsPlugin != 0) {
        gSystemCapabilities |= FRAMEBUFFER_EMULATION_DISABLED;
    }
}

u32 detect_emulator(void) {
    u32 magic;
    gProject64Edition = PROJECT64_UNIDENTIFIED;
    gSystemCapabilities = 0;
    gGraphicsPlugin = 0;
    if (osPiWriteIo(0x1ffb0000u, 0u) == 0 && osPiReadIo(0x1ffb0000u, &magic) == 0
        && magic == 0x00500000u) {
        gSystemCapabilities |= SUPPORTS_LIBPL;
        detect_graphics_plugin();
        return EMU_PARALLEL_LAUNCHER;
    }

    // If DPC registers are emulated, this is either console or a very accurate emulator
    if ((u32) IO_READ(DPC_PIPEBUSY_REG) | (u32) IO_READ(DPC_TMEM_REG)
        | (u32) IO_READ(DPC_BUFBUSY_REG)) {
        // Assume we have the ability to manipulate the framebuffer too.
        gSystemCapabilities |= SUPPORTS_SOFTWARE_FRAMEBUFFER;
        return EMU_CONSOLE;
    }

    // The double just below 1 converts to 1.0f with round-to-nearest. Wii VC
    // truncates this conversion even after the game selects round-to-nearest.
    // Load it at runtime so LTO cannot fold the rounding probe to a constant.
    const volatile f64 almostOne = 0.9999999999999999;
    const FloatRoundingMode roundingMode = fcr_get_rounding_mode();
    fcr_set_rounding_mode(FCR_RM_ROUND_TO_NEAREST);
    if (1.0f != round_double_to_float(almostOne)) {
        fcr_set_rounding_mode(roundingMode);
        return EMU_WIIVC;
    }
    gSystemCapabilities |= SUPPORTS_FLOAT_ROUNDING_MODE;
    fcr_set_rounding_mode(roundingMode);

    // If cache is emulated, then this is likely Simple64, or some other accurate emulator.
    if (check_cache_emulation()) {
        gSystemCapabilities |= SUPPORTS_CACHING;
        return EMU_OTHER;
    }

    // Perform a read from unmapped PIF ram.
    // On console and well behaved emulators, this echos back the lower half of
    // the requested memory address, repeating it if a whole word is requested.
    // So in this case, it should result in 0x01040104
    // A failed read can leave a stale zero, which would look like older Mupen.
    if (osPiReadIo(0x1fd00104u, &magic) != 0) {
        return EMU_OTHER;
    }
    if (magic == 0u) {
        // Older versions of mupen (and pre-2.12 ParallelN64) just always read 0
        return EMU_MUPEN;
    } else if (magic != 0x01040104u) {
        // cen64 does... something. The result is consistent, but not what it should be
        return EMU_OTHER;
    }

    __osPiGetAccess();
    while (IO_READ(PI_STATUS_REG) & (PI_STATUS_DMA_BUSY | PI_STATUS_IO_BUSY)) {
    }
    const u16 halfMagic = *((volatile u16 *) 0xbfd00106u);
    u16 dynamicHalf = halfMagic;
    u8 pj64RomBus = FALSE;
    if (halfMagic == 0 || halfMagic == 0x0106) {
        // Project64 4.x's x86 recompiler can return zero for a constant address.
        // Load the address from memory to exercise its general ROM read handler.
        const volatile u16 *volatile probe = (const volatile u16 *) 0xbfd00106u;
        dynamicHalf = *probe;
        // Ares also echoes the address and advances PI_CART_ADDR by four.
        // Project64 4.x returns zero for the register's low halfword instead of 0x010a.
        if (dynamicHalf == 0x0106 && IO_READ(PI_CART_ADDR_REG) == 0x1fd0010au) {
            pj64RomBus = *(const volatile u16 *) PHYS_TO_K1(PI_CART_ADDR_REG + 2) == 0;
        }
    }
    __osPiRelAccess();

    if (dynamicHalf == 0x0106) {
        if (!pj64RomBus) {
            return EMU_OTHER;
        }
        gProject64Edition = PROJECT64_STANDARD;
        return EMU_PROJECT64_4;
    }

    switch (halfMagic) {
        // This looks like it should be the expected result considering what we got when we
        // requested the whole word, but that's actually wrong. Later versions of mupen
        // (and the Simple64 fork of it) get this wrong.
        case 0x0104:
            return EMU_MUPEN;
        // If reading a word gives the correct response, but reading a halfword always gives 0,
        // use the CIC response to distinguish the older Project64 families.
        case 0x0000: {
            const u32 version = dynamicHalf == 0 ? get_legacy_pj64_version() : EMU_OTHER;
            if (version == EMU_PROJECT64_3) {
                gProject64Edition = detect_project64_3_edition();
            } else if (version == EMU_PROJECT64_1_OR_2) {
                gProject64Edition = PROJECT64_STANDARD;
            }
            return version;
        }
    }

    // Unrecognized responses do not establish an emulator family.
    return EMU_OTHER;
}
