#ifndef __FARCALL_H__
#define __FARCALL_H__

#ifdef __GNUC__
#define farcall(x) x
#define far __attribute__((long_call))
#pragma GCC diagnostic ignored                                                                         \
    "-Wattributes" // Workaround for a bug that produces errant warnings in gcc
#define near __attribute((near))
#else
#define farcall(x) (*(&(x)))
#define far
#define near
#endif

#endif

/*
Calls between resident code and executable overlays can exceed the range of a MIPS jump.
Declare the destination with `far`, and use `farcall` for the indirect-call fallback.

    far void print_text(s32 x, s32 y, const char *str);
    farcall(print_text)(10, 10, "test");

With GCC, the `far` declaration alone enables a long call. The build also passes `-mlong-calls` to
actor and level objects. Mark local calls within the same overlay `near` when appropriate.
An R_MIPS_26 relocation overflow can indicate a missing long call.

Load geo overlays containing code with LOAD_RAW_WITH_CODE so the loader maps the overlay and clears
its BSS.

    LOAD_RAW_WITH_CODE(SEGMENT_GROUPA_GEO, _group3_geoSegmentRomStart, _group3_geoSegmentRomEnd,
                       _group3_geoSegmentBssStart, _group3_geoSegmentBssEnd),

Reloading an overlay resets its variables. Put state that must survive a reload in resident code.
Executable overlays use 4 KiB-aligned TLB mappings. The game shares 31 TLB entries, each covering
up to two pages. Check exported level scripts for custom load commands and code includes after
re-exporting from Fast64.
*/
