OUTPUT_ARCH ("mips")

#define LINKER /* Removes externs from preprocessed script */
#define TARGET_N64
#include "include/segments.h"
#include "include/config.h"
#undef LINKER

#define BEGIN_SEG(name, addr) \
    _##name##SegmentStart = ADDR(.name); \
    _##name##SegmentRomStart = __romPos; \
    .name addr : AT(__romPos)

#define END_SEG(name) \
    _##name##SegmentEnd = ADDR(.name) + SIZEOF(.name); \
    _##name##SegmentRomEnd = __romPos + SIZEOF(.name); \
    __romPos += SIZEOF(.name);

#define BEGIN_NOLOAD(name) \
    _##name##SegmentBssStart = ADDR(.name.noload); \
    .name.noload (NOLOAD) :

#define END_NOLOAD(name) \
    _##name##SegmentBssEnd = ADDR(.name.noload) + SIZEOF(.name.noload); \
    _##name##SegmentBssSize = SIZEOF(.name.noload);

#define YAY0_SEG(name, segAddr) \
   BEGIN_SEG(name##_yay0, segAddr) \
   { \
      KEEP(BUILD_DIR/bin/name.szp.o(.data*)); \
      . = ALIGN(0x10); \
   } \
   END_SEG(name##_yay0) \
   _##name##_mio0SegmentRomStart = _##name##_yay0SegmentRomStart; \
   _##name##_mio0SegmentRomEnd   = _##name##_yay0SegmentRomEnd;

#define DEFINE_AREA_BANK(level, index) \
   BEGIN_SEG(level##_area_##index, SEG_ADDRESS(SEGMENT_AREA_DATA)) \
   { \
      KEEP(BUILD_DIR/levels/level/area##index##_data.szp.o(.data*)); \
      . = ALIGN(0x10); \
   } \
   END_SEG(level##_area_##index)

#define STANDARD_LEVEL(name) \
   BEGIN_SEG(name##_segment_7, 0x07000000) \
   { \
      KEEP(BUILD_DIR/levels/name/leveldata.szp.o(.data*)); \
      . = ALIGN(0x10); \
   } \
   END_SEG(name##_segment_7) \
   BEGIN_SEG(name, SEG_ADDRESS(SEGMENT_LEVEL_SCRIPT)) \
   { \
      KEEP(BUILD_DIR/levels/name/script.o(.*data*)); \
      KEEP(BUILD_DIR/levels/name/script.o(.text*)); \
      KEEP(BUILD_DIR/levels/name/script.o(.rodata*)); \
      KEEP(BUILD_DIR/levels/name/geo.o(.*data*)); \
      KEEP(BUILD_DIR/levels/name/geo.o(.text*)); \
      KEEP(BUILD_DIR/levels/name/geo.o(.rodata*)); \
   } \
   END_SEG(name) \
   BEGIN_NOLOAD(name) \
   { \
      KEEP(BUILD_DIR/levels/name/script.o(.bss*)); \
      KEEP(BUILD_DIR/levels/name/geo.o(.bss*)); \
   } \
   END_NOLOAD(name)

#define STANDARD_OBJECTS(name, segAddr, geoAddr) \
   BEGIN_SEG(name##_yay0, segAddr) \
   { \
      KEEP(BUILD_DIR/actors/name.szp.o(.data*)); \
      . = ALIGN(0x10); \
   } \
   END_SEG(name##_yay0) \
   BEGIN_SEG(name##_geo, geoAddr) \
   { \
      KEEP(BUILD_DIR/actors/name##_geo.o(.*data*)); \
      KEEP(BUILD_DIR/actors/name##_geo.o(.rodata*)); \
      KEEP(BUILD_DIR/actors/name##_geo.o(.text*)); \
   } \
   END_SEG(name##_geo) \
   BEGIN_NOLOAD(name##_geo) \
   { \
      KEEP(BUILD_DIR/actors/name##_geo.o(.bss*)); \
   } \
   END_NOLOAD(name##_geo) \
   _##name##_mio0SegmentRomStart = _##name##_yay0SegmentRomStart; \
   _##name##_mio0SegmentRomEnd = _##name##_yay0SegmentRomEnd;

#define LIBGODDARD_A BUILD_DIR[/\\]libgoddard.a

SECTIONS
{
   __romPos = 0;

   BEGIN_SEG(boot, 0x04000000)
   {
      KEEP(BUILD_DIR/asm/rom_header.o(.text*));
      KEEP(BUILD_DIR/asm/ipl3.o(.text*));
   }
   END_SEG(boot)

   . = (RAM_START + 0x400);
   BEGIN_NOLOAD(zbuffer)
   {
      BUILD_DIR/src/buffers/zbuffer.o(.bss*);
   }
   END_NOLOAD(zbuffer)

   . = _zbufferSegmentBssEnd;
   BEGIN_NOLOAD(buffers)
   {
      BUILD_DIR/src/buffers/buffers.o(.bss*);
      BUILD_DIR/src/audio/globals_start.o(.bss*);
      BUILD_DIR/src/audio/synthesis.o(.bss*);
      BUILD_DIR/src/audio/heap.o(.bss*);
      BUILD_DIR/src/audio/load.o(.bss*);
      BUILD_DIR/src/audio/data.o(.bss*);
      BUILD_DIR/src/audio*.o(.bss*);
      . = ALIGN(0x10);
      BUILD_DIR/src/buffers/gfx_output_buffer.o(.bss*);
   }
   END_NOLOAD(buffers)

   . = _buffersSegmentBssEnd;


/* hardcoded symbols to satisfy preliminary link for map parser */
#ifndef DEBUG_EXPORT_SYMBOLS
      _mapDataSegmentRomStart = 0;
#endif

   BEGIN_SEG(main, .)
   {
      KEEP(BUILD_DIR/asm/entry.o(.text*));
      KEEP(BUILD_DIR/asm/n64_assert.o(.text*));
      KEEP(BUILD_DIR/asm/round.o(.text*));
      KEEP(BUILD_DIR/asm/fcr31.o(.text*));

      BUILD_DIR/src/boot*.o(.text*);
      BUILD_DIR/src/usb*.o(.text*);
      BUILD_DIR/src/audio*.o(.text*);
      BUILD_DIR/src/debugger*.o(.text*);
#ifdef S2DEX_TEXT_ENGINE
      BUILD_DIR/src/s2d_engine*.o(.text*);
#endif
#ifdef LIBPL
      BUILD_DIR/lib/libpl*.o(.text*);
#endif
      BUILD_DIR/lib/librtc*.o(.text*);
      *ULTRALIB.a:*.o(.text*);
      *libnustd.a:*.o(.text*);
      *libgcc.a:*.o(.text*);
#if GCC_PROFILE
      *libgcov.a:*.o(.text*);
#endif
      lib/rspboot.o(.text*);
#include "rsptext.inc.ld"
      BUILD_DIR/lib/aspMain.o(.text*);
      lib/PR/audio/n_aspMain.o(.text*);
      _mainSegmentTextEnd = .;

      /* data */
      BUILD_DIR/asm/n64_assert.o(.*data*);
#if ENGINE_G16
      BUILD_DIR/src/boot*.o(.data* .rodata*);
      BUILD_DIR/src/audio*.o(.data* .rodata*);
#else
      BUILD_DIR/src/boot*.o(.*data*);
      BUILD_DIR/src/audio*.o(.*data*);
#endif
      BUILD_DIR/src/debugger*.o(.*data*);
#ifdef S2DEX_TEXT_ENGINE
      BUILD_DIR/src/s2d_engine*.o(.*data*);
#endif
#ifdef LIBPL
      BUILD_DIR/lib/libpl*.o(.*data*);
#endif
      BUILD_DIR/lib/librtc*.o(.*data*);
#if ENGINE_G16
      *ULTRALIB.a:*.o(EXCLUDE_FILE (*ULTRALIB.a:siacs.o) .data*);
#else
      *ULTRALIB.a:*.o(.data*);
#endif
      *libnustd.a:*.o(.data*);
#if GCC_PROFILE
      *libgcov.a:*.o(.data*);
#endif
#include "rspdata.inc.ld"
      BUILD_DIR/lib/aspMain.o(.data*);
      lib/PR/audio/n_aspMain.o(.data*);

      /* rodata */
      BUILD_DIR/src/boot*.o(.rodata*);
      BUILD_DIR/src/usb*.o(.rodata*);
      BUILD_DIR/src/audio*.o(.rodata*);
      BUILD_DIR/src/debugger*.o(.rodata*);
#ifdef S2DEX_TEXT_ENGINE
      BUILD_DIR/src/s2d_engine*.o(.rodata*);
#endif
#ifdef LIBPL
      BUILD_DIR/lib/libpl*.o(.rodata*);
#endif
      BUILD_DIR/lib/librtc*.o(.rodata*);
      *ULTRALIB.a:*.o(.rodata*);
      *libnustd.a:*.o(.rodata*);
      *libgcc.a:*.o(.rodata*);
#if GCC_PROFILE
      *libgcov.a:*.o(.rodata*);
#endif

#if ENGINE_G16
      . = ALIGN(0x10);
#endif
   }
   END_SEG(main)
   ASSERT(entry_point == _mainSegmentStart, "Boot entry must start the main image")
#if ENGINE_G16
   /* Keep the GP block contiguous with the boot image. */
   .main.gpdata ALIGN(0x10) : AT(__romPos)
   {
      _gpDataStart = .;
      _gp = _gpDataStart + 0x8000;
      BUILD_DIR/src/boot*.o(.sdata* .lit4 .lit8);
      BUILD_DIR/src/audio*.o(.sdata* .lit4 .lit8);
      BUILD_DIR/src/game*.o(.sdata* .lit4 .lit8);
      /* Preserve baseline GP constants while ordering hot collision functions. */
      BUILD_DIR/src/engine/math_util.o(.sdata* .lit4 .lit8);
      BUILD_DIR/src/engine*.o(.sdata* .lit4 .lit8);
      *ULTRALIB.a:siacs.o(.data*);
      . = ALIGN(0x10);
#if GCC_PROFILE
      *libgcov.a:*.o(.sdata* .lit4 .lit8);
      . = ALIGN(0x10);
#endif
      _gpDataEnd = .;
   }
   __romPos += SIZEOF(.main.gpdata);
   /* IPL3 loads this contiguous image; ClearRAM must preserve all GP initializers. */
   _mainSegmentEnd = _gpDataEnd;
   _mainSegmentRomEnd = __romPos;
#endif
   BEGIN_NOLOAD(main)
   {
#if ENGINE_G16
      _gpBssStart = .;
      BUILD_DIR/src/boot*.o(.sbss*);
      BUILD_DIR/src/audio*.o(.sbss*);
      BUILD_DIR/src/game*.o(.sbss*);
      BUILD_DIR/src/engine*.o(.sbss*);
      /* Keep the aligned PIF buffer and controller fields in their original section. */
      *ULTRALIB.a:controller.o(.bss*);
#if GCC_PROFILE
      *libgcov.a:*.o(.sbss*);
#endif
      _gpBssEnd = .;
#endif
      BUILD_DIR/src/boot*.o(.*bss*);
      BUILD_DIR/src/usb*.o(.*bss*);
      BUILD_DIR/src/audio*.o(.*bss*);
      BUILD_DIR/src/debugger*.o(.*bss*);
#ifdef S2DEX_TEXT_ENGINE
      BUILD_DIR/src/s2d_engine*.o(.*bss*);
#endif
#ifdef LIBPL
      BUILD_DIR/lib/libpl*.o(.*bss*);
#endif
      BUILD_DIR/lib/librtc*.o(.*bss*);
      *ULTRALIB.a:*.o(COMMON);
      *ULTRALIB.a:*.o(.scommon);
      *ULTRALIB.a:*.o(.*bss*);
      *libnustd.a:*.o(.bss*);
#if GCC_PROFILE
      *libgcov.a:*.o(.bss* COMMON);
#endif
      . = ALIGN(0x8);
   }
   END_NOLOAD(main)
#if ENGINE_G16
   ASSERT(_gpBssEnd - _gpDataStart <= 0x10000, "GP small data exceeds signed 16-bit window")
   ASSERT(_mainSegmentEnd - _mainSegmentStart == _mainSegmentRomEnd - _mainSegmentRomStart,
          "Boot GP data must be contiguous in ROM and RAM")
#endif

   . = _mainSegmentBssEnd;

   BEGIN_SEG(engine, .)
   {
      /* Group the recurring coin loop and its movement helpers. */
      . = ALIGN(128);
      BUILD_DIR/src/game/behavior_actions.o(.text.bhv_coin_loop);
      BUILD_DIR/src/game/object_helpers.o(.text.cur_obj_move_bouncing_coin);
      BUILD_DIR/src/game/object_helpers.o(.text.wdw_coin*);
      BUILD_DIR/src/game/object_helpers.o(.text.cur_obj_move_y);
      BUILD_DIR/src/game/object_helpers.o(.text.cur_obj_compute_vel_xz);
      BUILD_DIR/src/game/object_helpers.o(.text.cur_obj_apply_drag_xz);
      BUILD_DIR/src/game/object_helpers.o(.text.cur_obj_update_floor .text.cur_obj_update_floor.*);
      BUILD_DIR/src/game/object_helpers.o(.text.cur_obj_move_standard);
      BUILD_DIR/src/game/rendering_graph_node.o(.text.geo_process_object);
      /* Place frequently executed collision functions together. */
      BUILD_DIR/src/engine/surface_collision.o(.text.check_within_floor_triangle_bounds);
      BUILD_DIR/src/engine/surface_collision.o(.text.find_floor_from_list);
      BUILD_DIR/src/engine/surface_collision.o(.text.check_within_surface_triangle_bounds_f32);
      BUILD_DIR/src/engine/surface_collision.o(.text.find_wall_collisions_from_list);
      BUILD_DIR/src/engine/surface_collision.o(.text.find_static_floor_from_list);
      BUILD_DIR/src/engine/surface_collision.o(.text.find_floor);
      BUILD_DIR/src/engine/surface_collision.o(.text.find_ceil_from_list);
      BUILD_DIR/src/engine/surface_collision.o(.text.find_water_floor_from_list);
      BUILD_DIR/src/engine/surface_collision.o(.text.find_water_floor);
      BUILD_DIR/src/engine/surface_collision.o(.text.find_water_level);
      BUILD_DIR/src/engine/surface_collision.o(.text.find_water_level_and_floor);
      BUILD_DIR/src/engine/surface_collision.o(.text.find_ceil);
      BUILD_DIR/src/engine/surface_collision.o(.text.find_wall_collisions);
      BUILD_DIR/src/engine/surface_collision.o(.text.find_wall_collisions_in_cells);
      BUILD_DIR/src/engine/surface_collision.o(.text.find_vertical_surface_precise);
      BUILD_DIR/src/engine/surface_collision.o(.text.check_within_ceil_triangle_bounds);
      BUILD_DIR/src/engine/surface_collision.o(.text.resolve_and_return_wall_collisions);
      BUILD_DIR/src/engine/surface_collision.o(.text.floor_height_at_xz);
      BUILD_DIR/src/engine/surface_collision.o(.text.find_floor_precise_cached);
      BUILD_DIR/src/engine/surface_collision.o(.text.find_ceil_precise_cached);
      BUILD_DIR/src/engine/surface_collision.o(.text.find_wall_collisions_in_cells_with_height_groups);
      BUILD_DIR/src/engine/surface_collision.o(.text.f32_find_wall_collision);
      BUILD_DIR/src/engine/surface_collision.o(.text.find_poison_gas_level);
#if JRB_PERF_LINK_LAYOUT
#if ENGINE_LTO
#error JRB_PERF_LINK_LAYOUT requires ENGINE_LTO=0
#endif
      /* Experimental placement for the JRB vertical rejection pair. */
      BUILD_DIR/src/game/rendering_graph_node.o(.text.geo_jrb_object_outside_vertical_view);
      BUILD_DIR/src/game/rendering_graph_node.o(.text.geo_jrb_object_behind_terrain);
#endif
      BUILD_DIR/src/game*.o(.text*);
#if ENGINE_LTO
      BUILD_DIR/engine_lto.o(.text*);
#else
      BUILD_DIR/src/game/behavior_actions.o(.text*);
      BUILD_DIR/src/game/obj_behaviors_2.o(.text*);
      BUILD_DIR/src/game/obj_behaviors.o(.text*);
      BUILD_DIR/src/game/object_helpers.o(.text*);
      BUILD_DIR/src/game/rendering_graph_node.o(.text*);
      BUILD_DIR/src/engine/math_util.o(.text*);
      BUILD_DIR/src/engine/surface_collision.o(.text*);
      BUILD_DIR/src/engine/surface_load.o(.text*);
      BUILD_DIR/src/engine/graph_node.o(.text*);
#endif
      BUILD_DIR/src/engine*.o(.text*);
      _engineSegmentTextEnd = .;
      /* Input section alignment determines where resident data begins. */
      /* data */
#if ENGINE_LTO
      BUILD_DIR/engine_lto.o(.data*);
#endif
      BUILD_DIR/src/game*.o(.data*);
      BUILD_DIR/src/engine*.o(.data*);
      BUILD_DIR/src/usb*.o(.data*);
      /* sdata */
#if ENGINE_LTO
      BUILD_DIR/engine_lto.o(.sdata*);
#endif
      BUILD_DIR/src/game*.o(.sdata*);
      BUILD_DIR/src/engine*.o(.sdata*);
      BUILD_DIR/src/usb*.o(.data*);
      /* rodata */
#if ENGINE_LTO
      BUILD_DIR/engine_lto.o(.rodata*);
#endif
      BUILD_DIR/src/game*.o(.rodata*);
      BUILD_DIR/src/engine*.o(.rodata*);
      BUILD_DIR/src/usb*.o(.rodata*);
#if GCC_PROFILE
      . = ALIGN(4);
      __gcov_info_start = .;
      KEEP(*(.gcov_info))
      __gcov_info_end = .;
#endif
      . = ALIGN(0x10);
   }
   END_SEG(engine)
   BEGIN_NOLOAD(engine)
   {
#if ENGINE_LTO
      BUILD_DIR/engine_lto.o(.*bss*);
#endif
      BUILD_DIR/src/game*.o(.*bss*);
      BUILD_DIR/src/engine*.o(.bss*);
      . = ALIGN(0x40);
   }
   END_NOLOAD(engine)

   . = _engineSegmentBssEnd;
   BEGIN_NOLOAD(framebuffers)
   {
      BUILD_DIR/src/buffers/framebuffers.o(.bss*);
   }
   END_NOLOAD(framebuffers)

   __mainPoolStart = .;
   __mainPoolSize  = (RAM_END - .);

   __expansionRamStart = RAM_START + BASE_RDRAM_SIZE;
   #ifndef PRELIMINARY
         ASSERT((. <= __expansionRamStart), "Error: resident data extends into Expansion RAM.")
   #endif

   BEGIN_SEG(entry, 0x10000000)
   {
      BUILD_DIR/levels/entry.o(.data*);
   }
   END_SEG(entry)

   /* load YAY0 and level data */
   YAY0_SEG(segment2, 0x02000000)

   /* mario actor group */
   STANDARD_OBJECTS(group0,  0x04000000, 0x17000000)

   /* load the other actor groups */
   STANDARD_OBJECTS(group1,  0x05000000, 0x0C000000)
   STANDARD_OBJECTS(group2,  0x05000000, 0x0C000000)
   STANDARD_OBJECTS(group3,  0x05000000, 0x0C000000)
   STANDARD_OBJECTS(group4,  0x05000000, 0x0C000000)
   STANDARD_OBJECTS(group5,  0x05000000, 0x0C000000)
   STANDARD_OBJECTS(group6,  0x05000000, 0x0C000000)
   STANDARD_OBJECTS(group7,  0x05000000, 0x0C000000)
   STANDARD_OBJECTS(group8,  0x05000000, 0x0C000000)
   STANDARD_OBJECTS(group9,  0x05000000, 0x0C000000)
   STANDARD_OBJECTS(group10, 0x05000000, 0x0C000000)
   STANDARD_OBJECTS(group11, 0x05000000, 0x0C000000)
   STANDARD_OBJECTS(group12, 0x06000000, 0x0D000000)
   STANDARD_OBJECTS(group13, 0x06000000, 0x0D000000)
   STANDARD_OBJECTS(group14, 0x06000000, 0x0D000000)
   STANDARD_OBJECTS(group15, 0x06000000, 0x0D000000)
   STANDARD_OBJECTS(group16, 0x06000000, 0x0D000000)
   STANDARD_OBJECTS(group17, 0x06000000, 0x0D000000)

   /* load the common actor groups */
   STANDARD_OBJECTS(common0, 0x08000000, 0x0F000000)
   STANDARD_OBJECTS(common1, 0x03000000, 0x16000000)

   /* Compact course banks use the same segmented model pointers as the full groups. */
   YAY0_SEG(jrb_group4,  0x05000000)
   YAY0_SEG(jrb_group13, 0x06000000)
   YAY0_SEG(hmc_group6, 0x05000000)
   YAY0_SEG(bbh_group17, 0x06000000)
   YAY0_SEG(grounds_group10, 0x05000000)
   YAY0_SEG(grounds_group15, 0x06000000)
   YAY0_SEG(arena_common0, 0x08000000)
   YAY0_SEG(jrb_common0, 0x08000000)

   /* use segmented addressing for behaviors */
   BEGIN_SEG(behavior, 0x13000000)
   {
      KEEP(BUILD_DIR/src/behavior_data.o(.data*));
      KEEP(BUILD_DIR/src/behavior_data.o(.rodata*));
      KEEP(BUILD_DIR/src/behavior_data.o(.text*));
   }
   END_SEG(behavior)
   BEGIN_NOLOAD(behavior)
   {
      KEEP(BUILD_DIR/src/behavior_data.o(.bss*));
   }
   END_NOLOAD(behavior)


   /* The fixed-address menu overlay has to load on both RDRAM sizes. */
   BEGIN_SEG(goddard, (__expansionRamStart - GODDARD_SIZE))
   {
      KEEP(BUILD_DIR/src/menu*.o(.text*));
      _goddardSegmentTextEnd = .;
      KEEP(BUILD_DIR/src/menu*.o(.data*));
      KEEP(BUILD_DIR/src/menu*.o(.rodata*));
#ifdef KEEP_MARIO_HEAD
      KEEP(LIBGODDARD_A:*.o(.text*));
      KEEP(LIBGODDARD_A:gd_main.o(.data*));
      KEEP(LIBGODDARD_A:draw_objects.o(.data*));
      KEEP(LIBGODDARD_A:objects.o(.data*));
      KEEP(LIBGODDARD_A:particles.o(.data*));
      KEEP(LIBGODDARD_A:dynlist_proc.o(.data*));
      KEEP(LIBGODDARD_A:debug_utils.o(.data*));
      KEEP(LIBGODDARD_A:joints.o(.data*));
      KEEP(LIBGODDARD_A:shape_helper.o(.data*));
      KEEP(LIBGODDARD_A:renderer.o(.data*));
      KEEP(LIBGODDARD_A:gd_main.o(.rodata*));
      KEEP(LIBGODDARD_A:gd_memory.o(.rodata*));
      KEEP(LIBGODDARD_A:draw_objects.o(.rodata*));
      KEEP(LIBGODDARD_A:objects.o(.rodata*));
      KEEP(LIBGODDARD_A:skin_movement.o(.rodata*));
      KEEP(LIBGODDARD_A:particles.o(.rodata*));
      KEEP(LIBGODDARD_A:dynlist_proc.o(.rodata*));
      KEEP(LIBGODDARD_A:old_menu.o(.rodata*));
      KEEP(LIBGODDARD_A:debug_utils.o(.rodata*));
      KEEP(LIBGODDARD_A:joints.o(.rodata*));
      KEEP(LIBGODDARD_A:skin.o(.rodata*));
      KEEP(LIBGODDARD_A:gd_math.o(.rodata*));
      KEEP(LIBGODDARD_A:shape_helper.o(.rodata*));
      KEEP(LIBGODDARD_A:renderer.o(.rodata*));
#endif
      . = ALIGN(16);
   }
   END_SEG(goddard)
   BEGIN_NOLOAD(goddard)
   {
      KEEP(BUILD_DIR/src/menu*.o(.bss*));
#ifdef KEEP_MARIO_HEAD
      KEEP(LIBGODDARD_A:*.o(.bss*));
#endif
      . = ALIGN(16);
   }
   END_NOLOAD(goddard)

#ifdef PRELIMINARY
      GODDARD_SIZE = SIZEOF(.goddard) + SIZEOF(.goddard.noload);
#else
      ASSERT((_goddardSegmentStart >= __mainPoolStart), "Error: menu overlay overlaps resident data.")
      ASSERT((. <= __expansionRamStart), "Error: menu overlay extends into Expansion RAM.")
#endif

   /* 0x268020 0x268020-0 [0] */
   BEGIN_SEG(intro, 0x14000000)
   {
      KEEP(BUILD_DIR/levels/intro/script.o(.*data));
      KEEP(BUILD_DIR/levels/intro/script.o(.rodata*));
      KEEP(BUILD_DIR/levels/intro/script.o(.text*));
      KEEP(BUILD_DIR/levels/intro/geo.o(.data*));
   }
   END_SEG(intro)
   BEGIN_NOLOAD(intro)
   {
      KEEP(BUILD_DIR/levels/intro/script.o(.bss*));
   }
   END_NOLOAD(intro)
   BEGIN_SEG(intro_segment_7, 0x07000000)
   {
      KEEP(BUILD_DIR/levels/intro/leveldata.szp.o(.data*));
      . = ALIGN(0x10);
   }
   END_SEG(intro_segment_7)

   YAY0_SEG(debug_level_select, 0x07000000)
   YAY0_SEG(title_screen_bg,    0x0A000000)

#ifdef KEEP_MARIO_HEAD
   BEGIN_SEG(gd_dynlists, 0x04000000)
   {
      LIBGODDARD_A:dynlist_test_cube.o(.data*);
      LIBGODDARD_A:dynlist_unused.o(.data*);
      LIBGODDARD_A:dynlist_mario_face.o(.data*);
      LIBGODDARD_A:dynlists_mario_eyes.o(.data*);
      LIBGODDARD_A:dynlists_mario_eyebrows_mustache.o(.data*);
      LIBGODDARD_A:dynlist_mario_master.o(.data*);
      LIBGODDARD_A:anim_mario_mustache_right.o(.data*);
      LIBGODDARD_A:anim_mario_mustache_left.o(.data*);
      LIBGODDARD_A:anim_mario_lips_1.o(.data*);
      LIBGODDARD_A:anim_mario_lips_2.o(.data*);
      LIBGODDARD_A:anim_mario_eyebrows_1.o(.data*);
      LIBGODDARD_A:anim_group_1.o(.data*);
      LIBGODDARD_A:anim_group_2.o(.data*);
      LIBGODDARD_A:dynlist_test_cube.o(.rodata*);
      LIBGODDARD_A:dynlist_unused.o(.rodata*);
      LIBGODDARD_A:*.o(.data*);
      LIBGODDARD_A:*.o(.rodata*);
   }
   END_SEG(gd_dynlists)
#endif

   gMainLevels = __romPos;

   BEGIN_SEG(menu, 0x14000000)
   {
      KEEP(BUILD_DIR/levels/menu/script.o(.data*));
      KEEP(BUILD_DIR/levels/menu/geo.o(.data*));
   }
   END_SEG(menu)
   BEGIN_SEG(menu_segment_7, 0x07000000)
   {
      KEEP(BUILD_DIR/levels/menu/leveldata.szp.o(.data*));
      . = ALIGN(0x10);
   }
   END_SEG(menu_segment_7)

   BEGIN_SEG(bunny_segment_7, 0x07000000)
   {
      KEEP(BUILD_DIR/levels/ending/bunny.szp.o(.data*));
      . = ALIGN(0x10);
   }
   END_SEG(bunny_segment_7)
   ASSERT(dl_bunny_end_screen == dl_cake_end_screen, "Ending display lists must share an entry address")

   BEGIN_SEG(scripts, 0x15000000)
   {
      BUILD_DIR/levels/scripts.o(.data*);
   }
   END_SEG(scripts)

   YAY0_SEG(water_skybox,       0x0A000000)
   YAY0_SEG(ccm_skybox,         0x0A000000)
   YAY0_SEG(clouds_skybox,      0x0A000000)
   YAY0_SEG(bitfs_skybox,       0x0A000000)
   YAY0_SEG(wdw_skybox,         0x0A000000)
   YAY0_SEG(cloud_floor_skybox, 0x0A000000)
   YAY0_SEG(ssl_skybox,         0x0A000000)
   YAY0_SEG(bbh_skybox,         0x0A000000)
   YAY0_SEG(bidw_skybox,        0x0A000000)
   YAY0_SEG(bits_skybox,        0x0A000000)

   // Texture bins
#define DEFINE_COURSE_TEXTURES(level) \
   BEGIN_SEG(level##_textures, SEG_ADDRESS(SEGMENT_TEXTURE)) \
   { \
      KEEP(BUILD_DIR/levels/level/course_textures.szp.o(.data*)); \
      . = ALIGN(0x10); \
   } \
   END_SEG(level##_textures)
   #include "levels/course_texture_banks.h"
   #undef DEFINE_COURSE_TEXTURES
   YAY0_SEG(effect,   0x0B000000)

#define STUB_LEVEL(_0, _1, _2, _3, _4, _5, _6, _7, _8)
#define DEFINE_LEVEL(_0, _1, _2, folder, _4, _5, _6, _7, _8, _9, _10) STANDARD_LEVEL(folder)

   #include "levels/level_defines.h"

   #include "levels/area_banks.h"
   #undef DEFINE_AREA_BANK

#undef STUB_LEVEL
#undef DEFINE_LEVEL

   /* Dialog strings are addressed by their ROM offsets for individual DMA reads. */
   BEGIN_SEG(dialog_text, __romPos)
   {
      KEEP(*(.dialog_text));
      . = ALIGN(0x10);
   }
   END_SEG(dialog_text)

   /* 4E9FA0-? [?] */
   BEGIN_SEG(assets, __romPos)
   {
      KEEP(BUILD_DIR/assets/mario_anim_data.o(.data*));
      KEEP(BUILD_DIR/assets/mario_anim_data.o(.rodata*));
      KEEP(BUILD_DIR/assets/demo_data.o(.data*));
      KEEP(BUILD_DIR/sound/sound_data.o(.data*));
   }
   END_SEG(assets)

#ifdef DEBUG_EXPORT_SYMBOLS
   BEGIN_SEG(mapData, 0) ALIGN(16) {
#ifndef PRELIMINARY
      KEEP(BUILD_DIR/sm64.sym.o(.data*));
#endif
   }
   END_SEG(mapData)
#endif
   /* DWARF debug sections.
      Symbols in the DWARF debugging sections are relative to the beginning
      of the section so we begin them at 0.  */
   .debug_rnglists 0 : { *(.debug_rnglists) }
   .debug_line_str 0 : { *(.debug_line_str) }
   /* DWARF 1 */
   .debug          0 : { *(.debug) }
   .line           0 : { *(.line) }
   /* GNU DWARF 1 extensions */
   .debug_srcinfo  0 : { *(.debug_srcinfo) }
   .debug_sfnames  0 : { *(.debug_sfnames) }
   /* DWARF 1.1 and DWARF 2 */
   .debug_aranges  0 : { *(.debug_aranges) }
   .debug_pubnames 0 : { *(.debug_pubnames) }
   /* DWARF 2 */
   .debug_info     0 : { *(.debug_info .gnu.linkonce.wi.*) }
   .debug_abbrev   0 : { *(.debug_abbrev) }
   .debug_line     0 : { *(.debug_line .debug_line.* .debug_line_end ) }
   .debug_frame    0 : { *(.debug_frame) }
   .debug_str      0 : { *(.debug_str) }
   .debug_loc      0 : { *(.debug_loc) }
   .debug_macinfo  0 : { *(.debug_macinfo) }
   /* SGI/MIPS DWARF 2 extensions */
   .debug_weaknames 0 : { *(.debug_weaknames) }
   .debug_funcnames 0 : { *(.debug_funcnames) }
   .debug_typenames 0 : { *(.debug_typenames) }
   .debug_varnames  0 : { *(.debug_varnames) }
   /* DWARF 3 */
   .debug_pubtypes 0 : { *(.debug_pubtypes) }
   .debug_ranges   0 : { *(.debug_ranges) }
   /* DWARF Extension.  */
   .debug_macro    0 : { *(.debug_macro) }
   .gnu.attributes 0 : { KEEP (*(.gnu.attributes)) }
   /* Discard everything not specifically mentioned above. */
   /DISCARD/ :
   {
      *(*);
   }
}
