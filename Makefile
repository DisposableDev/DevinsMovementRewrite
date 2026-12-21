# Makefile to rebuild SM64 split image

include make/util.mk

# Queries, cleanup, and the default wrapper do not prepare build inputs.
QUALITY_CONFIG_ONLY := $(if $(filter-out default clean distclean print-% quality-flags,$(or $(MAKECMDGOALS),default)),,1)
DRY_RUN := $(findstring n,$(firstword -$(MAKEFLAGS)))

# Default target
default:
	@$(MAKE) --no-print-directory $(default-job-flags) -C tools
	@$(MAKE) --no-print-directory $(default-job-flags) all

TARGET_STRING := sm64

# Preprocessor definitions
DEFINES :=

SRC_DIRS :=
USE_DEBUG := 0
$(eval $(call validate-option,USE_DEBUG,0 1))

#==============================================================================#
# Build Options                                                                #
#==============================================================================#

# These options can either be set by building with 'make SETTING=value'.
# 'make clean' may be required first.

# Build for the N64 (turn this off for ports)
TARGET_N64 ?= 1

# Link the pool and menu overlay for the selected RDRAM capacity.
RAM_MB ?= 8
$(eval $(call validate-option,RAM_MB,4 8))
ifeq ($(RAM_MB),4)
  DEFINES += BASE_RDRAM_ONLY=1
  RAM_BUILD_SUFFIX := _4mib
endif

# Platform: Nintendo 64 only.
CONSOLE ?= n64
$(eval $(call validate-option,CONSOLE,n64))
INCLUDE_DIRS += include/n64
LIBS_DIR := lib/n64

# Game builds use GCC. Clang remains the source-quality analysis frontend.
COMPILER ?= gcc
ifeq ($(MAKECMDGOALS),quality-flags)
  $(eval $(call validate-option,COMPILER,gcc clang))
else
  $(eval $(call validate-option,COMPILER,gcc))
endif
QUALITY_CLANG := $(if $(filter clang,$(COMPILER)),1,0)

# Experimental LTO within the resident engine segment; normal builds stay native.
ENGINE_LTO ?= 0
$(eval $(call validate-option,ENGINE_LTO,0 1))
ENGINE_LTO_BUILD_SUFFIX :=
ifeq ($(ENGINE_LTO),1)
  ifneq ($(COMPILER),gcc)
    $(error ENGINE_LTO requires COMPILER=gcc)
  endif
  ifneq ($(TARGET_N64),1)
    $(error ENGINE_LTO requires TARGET_N64=1)
  endif
  ifneq ($(CONSOLE),n64)
    $(error ENGINE_LTO requires CONSOLE=n64)
  endif
  ENGINE_LTO_BUILD_SUFFIX := _engine_lto
endif

# Branch-counter capture; separate output, disabled in ordinary builds.
GCC_PROFILE ?= 0
$(eval $(call validate-option,GCC_PROFILE,0 1))
GCC_PROFILE_BUILD_SUFFIX :=
ifeq ($(GCC_PROFILE),1)
  ifneq ($(COMPILER),gcc)
    $(error GCC_PROFILE requires COMPILER=gcc)
  endif
  ifneq ($(TARGET_N64),1)
    $(error GCC_PROFILE requires TARGET_N64=1)
  endif
  ifneq ($(CONSOLE),n64)
    $(error GCC_PROFILE requires CONSOLE=n64)
  endif
  ifneq ($(ENGINE_LTO),0)
    $(error GCC_PROFILE requires ENGINE_LTO=0)
  endif
  GCC_PROFILE_BUILD_SUFFIX := _gcc_profile
endif
DEFINES += GCC_PROFILE=$(GCC_PROFILE)

# GP-relative resident engine; permanent small data is boot-loaded.
# Set ENGINE_G16=0 to restore ordinary addressing.
ENGINE_G16 ?= 1
$(eval $(call validate-option,ENGINE_G16,0 1))
ENGINE_G16_BUILD_SUFFIX :=
ENGINE_G16_LDFLAGS :=
ifeq ($(ENGINE_G16),1)
  # Clang may read the enabled source for quality checks without building a ROM.
  ifeq ($(QUALITY_CONFIG_ONLY),)
    ifneq ($(COMPILER),gcc)
      $(error ENGINE_G16 requires COMPILER=gcc)
    endif
  endif
  ifneq ($(TARGET_N64),1)
    $(error ENGINE_G16 requires TARGET_N64=1)
  endif
  ifneq ($(CONSOLE),n64)
    $(error ENGINE_G16 requires CONSOLE=n64)
  endif
  ifneq ($(ENGINE_LTO),0)
    $(error Test ENGINE_G16 separately from ENGINE_LTO)
  endif
  ENGINE_G16_LDFLAGS := -G 16 --wrap=osCreateThread
else
  ENGINE_G16_BUILD_SUFFIX := _engine_g0
endif
DEFINES += ENGINE_G16=$(ENGINE_G16)


# LIBGCCDIR - selects the libgcc configuration for checking for dividing by zero
#   trap - use GCC's teq instructions, unsupported by some emulators
#   divbreak - use break instructions as in IDO (project default)
#   nocheck - omit the check. Division by zero remains undefined.
LIBGCCDIR ?= divbreak
$(eval $(call validate-option,LIBGCCDIR,trap divbreak nocheck))


# Persistent storage: 32 KB SRAM is required by player statistics.
SAVETYPE ?= sram
$(eval $(call validate-option,SAVETYPE,sram))
DEFINES += SRAM=1

# Build the English North American ROM. Keep VERSION=us for existing commands.
VERSION ?= us
ifneq ($(VERSION),us)
  $(error Value of VERSION must be us)
endif

# Conservative audio-quality trial; 0 restores the original synthesis settings.
AUDIO_QUALITY_TRIAL ?= 0
$(eval $(call validate-option,AUDIO_QUALITY_TRIAL,0 1))
DEFINES += AUDIO_QUALITY_TRIAL=$(AUDIO_QUALITY_TRIAL)
# Use the accepted combined trial; 0 restores normal audio.
AUDIO_TRIAL ?= 10
$(eval $(call validate-option,AUDIO_TRIAL,0 1 2 3 4 5 6 7 8 9 10))
DEFINES += AUDIO_TRIAL=$(AUDIO_TRIAL)
# Experimental command format requires an RSP that executes the custom microcode.
AUDIO_LINEAR_ENVELOPES ?= 0
$(eval $(call validate-option,AUDIO_LINEAR_ENVELOPES,0 1))
DEFINES += AUDIO_LINEAR_ENVELOPES=$(AUDIO_LINEAR_ENVELOPES)
AUDIO_LOW_LATENCY ?= 0
$(eval $(call validate-option,AUDIO_LOW_LATENCY,0 1))
DEFINES += AUDIO_LOW_LATENCY=$(AUDIO_LOW_LATENCY)
AUDIO_MUPEN_SAMPLE_CLOCK ?= 1
$(eval $(call validate-option,AUDIO_MUPEN_SAMPLE_CLOCK,0 1))
DEFINES += AUDIO_MUPEN_SAMPLE_CLOCK=$(AUDIO_MUPEN_SAMPLE_CLOCK)
ifneq ($(AUDIO_TRIAL),0)
  ifneq ($(filter 1,$(AUDIO_QUALITY_TRIAL) $(AUDIO_LINEAR_ENVELOPES)),)
    $(error AUDIO_TRIAL must be tested separately from the older audio experiments)
  endif
endif
# Normal builds keep the established ROM path used by play/aplay.
AUDIO_BUILD_SUFFIX :=
ifeq ($(AUDIO_LINEAR_ENVELOPES),1)
  AUDIO_BUILD_SUFFIX := _audio_linear
else ifeq ($(AUDIO_QUALITY_TRIAL),1)
  AUDIO_BUILD_SUFFIX := _audio_trial
else ifneq ($(AUDIO_TRIAL),10)
  AUDIO_BUILD_SUFFIX := _audio_trial_$(AUDIO_TRIAL)
endif

ifeq ($(AUDIO_LOW_LATENCY),1)
  AUDIO_BUILD_SUFFIX := $(AUDIO_BUILD_SUFFIX)_audio_immediate
endif
ifeq ($(AUDIO_MUPEN_SAMPLE_CLOCK),0)
  AUDIO_BUILD_SUFFIX := $(AUDIO_BUILD_SUFFIX)_audio_clock_off
endif

DEFINES += VERSION_US=1

# FIXLIGHTS - converts light objects to light color commands for assets, needed for vanilla-style lighting
FIXLIGHTS ?= 1

#----------------
# Debug Switches - Comment these out to remove the functionality, then run `make clean`
#----------------
# Export symbols and stack trace data for crash screen
DEBUG_EXPORT_SYMBOLS := 1
# Include line data, at the cost of a significantly longer link time and a few extra megabytes of ROM
DEBUG_EXPORT_ALL_LINES := 0
# Crash Screen: enable symbol-assisted stack trace. Adds a bit more code to (somewhat) intelligently walk the stack.
# Requires DEBUG_EXPORT_SYMBOLS to be enabled too
# If disabled, stack trace will just dump the memory at the stack pointer, from which one can cross-reference with the function map.
DEBUG_FULL_STACK_TRACE := 1

ifeq ($(DEBUG_EXPORT_SYMBOLS),1)
  ifeq ($(DEBUG_EXPORT_ALL_LINES),1)
  	DEBUG_EXPORT_ALL_LINES_FLAG += --all-lines
  	DEFINES += DEBUG_EXPORT_ALL_LINES=1
  endif
  DEFINES += DEBUG_EXPORT_SYMBOLS=1
  GENERATE_DWARF := -gdwarf-4
  DEFAULT_OPT_FLAGS += $(GENERATE_DWARF)
  SYMBOL_TABLE = $(BUILD_DIR)/sm64.sym.o
endif
ifeq ($(DEBUG_FULL_STACK_TRACE),1)
  DEFINES += DEBUG_FULL_STACK_TRACE=1
endif

TARGET := sm64


# GRUCODE - selects which RSP microcode to use.
#   f3dex   -
#   f3dex2  -
#   l3dex2  - F3DEX2 version that only renders in wireframe
#   f3dzex  - newer, experimental microcode used in Animal Crossing
#   super3d - extremely experimental version of Fast3D lacking many features for speed
GRUCODE ?= f3dzex
$(eval $(call validate-option,GRUCODE,f3dex f3dex2 f3dex2pl f3dzex super3d l3dex2))

ifeq ($(GRUCODE),f3dex) # Fast3DEX
  DEFINES += F3DEX_GBI=1 F3DEX_GBI_SHARED=1
else ifeq ($(GRUCODE),f3dex2) # Fast3DEX2
  DEFINES += F3DEX_GBI_2=1 F3DEX_GBI_SHARED=1
else ifeq ($(GRUCODE),l3dex2) # Line3DEX2
  DEFINES += L3DEX2_GBI=1 L3DEX2_ALONE=1 F3DEX_GBI_2=1 F3DEX_GBI_SHARED=1
else ifeq ($(GRUCODE),f3dex2pl) # Fast3DEX2_PosLight
  DEFINES += F3DEX2PL_GBI=1 F3DEX_GBI_2=1 F3DEX_GBI_SHARED=1
else ifeq ($(GRUCODE),f3dzex) # Fast3DZEX (2.08J / Animal Forest - Dōbutsu no Mori)
  DEFINES += F3DZEX_NON_GBI_2=1 F3DEX_GBI_2=1 F3DEX_GBI_SHARED=1
else ifeq ($(GRUCODE),super3d) # Super3D
  $(warning Super3D is experimental. Try at your own risk.)
  DEFINES += SUPER3D_GBI=1 F3D_NEW=1
endif

# TEXT ENGINES
#   s2dex_text_engine - Text Engine by someone2639
TEXT_ENGINE := none
$(eval $(call validate-option,TEXT_ENGINE,none s2dex_text_engine))

ifeq ($(TEXT_ENGINE), s2dex_text_engine)
  DEFINES += S2DEX_GBI_2=1 S2DEX_TEXT_ENGINE=1
  SRC_DIRS += src/s2d_engine
endif
# add more text engines here

#==============================================================================#
# Optimization flags                                                           #
#==============================================================================#

# The general code optimization flag that governs the compiler's overall strategy.
# Some valid values are: [-O0, -O1, -O2, -O3, -Ofast, -Os]
# Set to -O0 (or comment out) to turn off code optimization, then run `make clean`
GENERAL_OPTIMIZATION_LEVEL := -Os

# Default non-gcc opt flags
DEFAULT_OPT_FLAGS += $(GENERAL_OPTIMIZATION_LEVEL) -ffinite-math-only -fno-signed-zeros -fno-math-errno
# Keep floating-point evaluation order. Reassociation can change movement and collision results.
SAFETY_OPT_FLAGS = -ftrapping-math -fno-associative-math

# Main opt flags
GCC_MAIN_OPT_FLAGS = \
  $(DEFAULT_OPT_FLAGS) $(SAFETY_OPT_FLAGS) \
  --param case-values-threshold=20 \
  --param max-completely-peeled-insns=10 \
  --param max-unrolled-insns=10 \
  -finline-limit=1 \
  -freorder-blocks-algorithm=simple  \
  -ffunction-sections \
  -fdata-sections

# Surface Collision
GCC_COLLISION_OPT_FLAGS = \
  $(DEFAULT_OPT_FLAGS) $(SAFETY_OPT_FLAGS) \
  --param case-values-threshold=20 \
  --param max-completely-peeled-insns=100 \
  --param max-unrolled-insns=100 \
  -finline-limit=0 \
  -fno-inline \
  -freorder-blocks-algorithm=simple  \
  -ffunction-sections \
  -fdata-sections \
  -falign-functions=32

# Math Util
GCC_MATH_UTIL_OPT_FLAGS = \
  $(DEFAULT_OPT_FLAGS) $(SAFETY_OPT_FLAGS) \
  -fno-unroll-loops \
  -fno-peel-loops \
  --param case-values-threshold=20  \
  -ffunction-sections \
  -fdata-sections \
  -falign-functions=32
#   - setting any sort of -finline-limit has shown to worsen performance with math_util.c,
#     lower values were the worst, the higher you go - the closer performance gets to not setting it at all

# Rendering graph node
GCC_GRAPH_NODE_OPT_FLAGS = \
  $(DEFAULT_OPT_FLAGS) $(SAFETY_OPT_FLAGS) \
  --param case-values-threshold=20 \
  --param max-completely-peeled-insns=100 \
  --param max-unrolled-insns=100 \
  -finline-limit=0 \
  -freorder-blocks-algorithm=simple  \
  -ffunction-sections \
  -fdata-sections \
  -falign-functions=32
#==============================================================================#

ifeq ($(QUALITY_CLANG),0)
  MIPSISET     := -mips3
  OPT_FLAGS           := $(GCC_MAIN_OPT_FLAGS)
  COLLISION_OPT_FLAGS  = $(GCC_COLLISION_OPT_FLAGS)
  MATH_UTIL_OPT_FLAGS  = $(GCC_MATH_UTIL_OPT_FLAGS)
  GRAPH_NODE_OPT_FLAGS = $(GCC_GRAPH_NODE_OPT_FLAGS)
else
  # Analysis-only frontend settings; no Clang game build is supported.
  # Clang doesn't support ABI 'o32' for 'mips3'
  MIPSISET     := -mips2
  OPT_FLAGS    := $(DEFAULT_OPT_FLAGS)
  COLLISION_OPT_FLAGS  = $(DEFAULT_OPT_FLAGS)
  MATH_UTIL_OPT_FLAGS  = $(DEFAULT_OPT_FLAGS)
  GRAPH_NODE_OPT_FLAGS = $(DEFAULT_OPT_FLAGS)
endif

# UNF - whether to use UNFLoader flashcart library
#   1 - includes code in ROM
#   0 - does not
UNF ?= 0
$(eval $(call validate-option,UNF,0 1))

# if `unf` is a target, make sure that UNF is set
ifneq ($(filter unf,$(MAKECMDGOALS)),)
	UNF = 1
endif

ifeq ($(UNF),1)
  DEFINES += UNF=1
  SRC_DIRS += src/usb
endif

# ISVPRINT - whether to fake IS-Viewer presence,
# allowing for usage of CEN64 (and possibly Project64) to print messages to terminal.
#   1 - includes code in ROM
#   0 - does not
ISVPRINT ?= 0
$(eval $(call validate-option,ISVPRINT,0 1))
ifeq ($(ISVPRINT),1)
  DEFINES += ISVPRINT=1
  USE_DEBUG := 1
endif

# Reproducible TAS ROMs use their own build directory, including seed zero.
ifneq ($(strip $(RNG_SEED)),)
  ifneq ($(shell python3 -c 'import sys,re; v=sys.argv[1]; print(int(bool(re.fullmatch("0|[1-9][0-9]{0,9}",v)) and int(v)<2**32))' '$(subst ','"'"',$(RNG_SEED))'),1)
    $(error RNG_SEED must be a decimal integer from 0 to 4294967295)
  endif
  RNG_BUILD_SUFFIX := _seed$(RNG_SEED)
endif

# Bare aplay uses production defaults. Explicit APLAY_BUILD uses a separate shortcut build.
APLAY_BUILD ?= 0
$(eval $(call validate-option,APLAY_BUILD,0 1))
ifeq ($(APLAY_BUILD),1)
  override USE_DEBUG := 0
  DEFINES += APLAY_BUILD=1
  APLAY_BUILD_SUFFIX := _aplay
endif

ifeq ($(USE_DEBUG),1)
  ULTRALIB := ultra_d
  DEFINES += DEBUG=1 OVERWRITE_OSPRINT=1
  DEBUG_BUILD_SUFFIX := _debug
else ifeq ($(UNF),1)
  ULTRALIB := ultra
  DEFINES += _FINALROM=1 NDEBUG=1 OVERWRITE_OSPRINT=1
else
  ULTRALIB := ultra_rom
  DEFINES += _FINALROM=1 NDEBUG=1 OVERWRITE_OSPRINT=0
endif

# Reject requests to enable the retired movie decoder.
ifneq ($(filter-out 0,$(HVQM)),)
  $(error HVQM movie playback has been retired)
endif

# LIBPL - whether to include libpl library for interfacing with Parallel Launcher
# (library will be pulled into repo after building with this enabled for the first time)
#   1 - includes code in ROM
#   0 - does not
LIBPL ?= 0
LIBPL_DIR := lib/libpl
$(eval $(call validate-option,LIBPL,0 1))
ifeq ($(LIBPL),1)
  DEFINES += LIBPL=1
  SRC_DIRS += $(LIBPL_DIR)
endif

FIRE_SPITTER_SLEEP_TRIAL ?= 0
$(eval $(call validate-option,FIRE_SPITTER_SLEEP_TRIAL,0 1))
DEFINES += FIRE_SPITTER_SLEEP_TRIAL=$(FIRE_SPITTER_SLEEP_TRIAL)

SKEETER_WATER_SLEEP_TRIAL ?= 0
$(eval $(call validate-option,SKEETER_WATER_SLEEP_TRIAL,0 1))
DEFINES += SKEETER_WATER_SLEEP_TRIAL=$(SKEETER_WATER_SLEEP_TRIAL)

# Ground Skeeter patrol trial: 2 enables it; Whomp and Chuckya patrols sleep by default.
ENEMY_PATROL_SLEEP_TRIAL ?= 0
$(eval $(call validate-option,ENEMY_PATROL_SLEEP_TRIAL,0 2))
DEFINES += ENEMY_PATROL_SLEEP_TRIAL=$(ENEMY_PATROL_SLEEP_TRIAL)

PERFORMANCE_CAPTURE ?= 0
COLLISION_PROFILING ?= 0
JRB_PERF_TRIALS ?= 0
JRB_PERF_LINK_LAYOUT ?= 0
PERSISTENT_DYNAMIC_SURFACES ?= 0
DORRIE_STATIONARY_SURFACES ?= 1
JRB_STATIONARY_SURFACES ?= 1
$(eval $(call validate-option,PERFORMANCE_CAPTURE,0 1))
$(eval $(call validate-option,COLLISION_PROFILING,0 1))
$(eval $(call validate-option,JRB_PERF_TRIALS,0 1))
$(eval $(call validate-option,JRB_PERF_LINK_LAYOUT,0 1))
$(eval $(call validate-option,PERSISTENT_DYNAMIC_SURFACES,0 1))
$(eval $(call validate-option,DORRIE_STATIONARY_SURFACES,0 1))
$(eval $(call validate-option,JRB_STATIONARY_SURFACES,0 1))
DEFINES += PERFORMANCE_CAPTURE=$(PERFORMANCE_CAPTURE) COLLISION_PROFILING=$(COLLISION_PROFILING) PERSISTENT_DYNAMIC_SURFACES=$(PERSISTENT_DYNAMIC_SURFACES)
DEFINES += DORRIE_STATIONARY_SURFACES=$(DORRIE_STATIONARY_SURFACES) JRB_STATIONARY_SURFACES=$(JRB_STATIONARY_SURFACES)
ifeq ($(GCC_PROFILE),1)
  ifneq ($(PERFORMANCE_CAPTURE),1)
    $(error GCC_PROFILE requires PERFORMANCE_CAPTURE=1 for ISViewer capture)
  endif
  ifneq ($(ENGINE_G16),1)
    $(error This initial GCC_PROFILE setup requires ENGINE_G16=1)
  endif
endif
PERFORMANCE_BUILD_SUFFIX :=
ifeq ($(PERFORMANCE_CAPTURE),1)
  PERFORMANCE_BUILD_SUFFIX := _capture
endif
ifeq ($(COLLISION_PROFILING),1)
  PERFORMANCE_BUILD_SUFFIX := $(PERFORMANCE_BUILD_SUFFIX)_collision
endif
ifeq ($(JRB_PERF_TRIALS),1)
  DEFINES += JRB_PERF_TRIALS=1
  PERFORMANCE_BUILD_SUFFIX := $(PERFORMANCE_BUILD_SUFFIX)_jrb_trials
endif
ifeq ($(JRB_PERF_LINK_LAYOUT),1)
  PERFORMANCE_BUILD_SUFFIX := $(PERFORMANCE_BUILD_SUFFIX)_jrb_layout
endif
ifeq ($(PERSISTENT_DYNAMIC_SURFACES),1)
  PERFORMANCE_BUILD_SUFFIX := $(PERFORMANCE_BUILD_SUFFIX)_persistent_surfaces
endif
ifeq ($(JRB_STATIONARY_SURFACES),0)
  PERFORMANCE_BUILD_SUFFIX := $(PERFORMANCE_BUILD_SUFFIX)_no_jrb_stationary
endif
ifeq ($(DORRIE_STATIONARY_SURFACES),0)
  PERFORMANCE_BUILD_SUFFIX := $(PERFORMANCE_BUILD_SUFFIX)_no_dorrie_stationary
endif

ifeq ($(FIRE_SPITTER_SLEEP_TRIAL),1)
  PERFORMANCE_BUILD_SUFFIX := $(PERFORMANCE_BUILD_SUFFIX)_fire_spitter_sleep
endif

ifeq ($(SKEETER_WATER_SLEEP_TRIAL),1)
  PERFORMANCE_BUILD_SUFFIX := $(PERFORMANCE_BUILD_SUFFIX)_skeeter_water_sleep
endif

ifneq ($(ENEMY_PATROL_SLEEP_TRIAL),0)
  PERFORMANCE_BUILD_SUFFIX := $(PERFORMANCE_BUILD_SUFFIX)_patrol_sleep_$(ENEMY_PATROL_SLEEP_TRIAL)
endif

# Production uses authenticated feedback when compatible; explicit 1 remains strict.
ifeq ($(TARGET_N64):$(CONSOLE):$(COMPILER):$(ENGINE_G16):$(ENGINE_LTO):$(GCC_PROFILE):$(PERFORMANCE_CAPTURE):$(COLLISION_PROFILING),1:n64:gcc:1:0:0:0:0)
RENDERER_PROFILE ?= auto
MATH_PROFILE ?= auto
RESIDENT_ZERO_BSS ?= 1
else
RENDERER_PROFILE ?= 0
MATH_PROFILE ?= 0
RESIDENT_ZERO_BSS ?= 0
endif
export RENDERER_PROFILE
$(eval $(call validate-option,RENDERER_PROFILE,0 1 auto))
RENDERER_PROFILE_BUILD_SUFFIX :=
ifneq ($(filter 1 auto,$(RENDERER_PROFILE)),)
ifneq ($(TARGET_N64):$(CONSOLE):$(COMPILER):$(ENGINE_G16):$(ENGINE_LTO):$(GCC_PROFILE):$(PERFORMANCE_CAPTURE):$(COLLISION_PROFILING),1:n64:gcc:1:0:0:0:0)
$(error RENDERER_PROFILE requires production N64/GCC/G16, LTO0, GCC_PROFILE0, capture0, collision0)
endif
RENDERER_PROFILE_BUILD_SUFFIX := _renderer_profile
endif

export MATH_PROFILE
$(eval $(call validate-option,MATH_PROFILE,0 1 auto))
MATH_PROFILE_BUILD_SUFFIX :=
ifneq ($(filter 1 auto,$(MATH_PROFILE)),)
ifneq ($(TARGET_N64):$(CONSOLE):$(COMPILER):$(ENGINE_G16):$(ENGINE_LTO):$(GCC_PROFILE):$(PERFORMANCE_CAPTURE):$(COLLISION_PROFILING),1:n64:gcc:1:0:0:0:0)
$(error MATH_PROFILE requires production N64/GCC/G16, LTO0, GCC_PROFILE0, capture0, collision0)
endif
MATH_PROFILE_BUILD_SUFFIX := _math_profile
endif

export RESIDENT_ZERO_BSS
$(eval $(call validate-option,RESIDENT_ZERO_BSS,0 1))
RESIDENT_ZERO_BSS_BUILD_SUFFIX :=
ifeq ($(RESIDENT_ZERO_BSS),1)
ifneq ($(TARGET_N64):$(CONSOLE):$(COMPILER):$(ENGINE_G16):$(ENGINE_LTO):$(GCC_PROFILE):$(PERFORMANCE_CAPTURE):$(COLLISION_PROFILING),1:n64:gcc:1:0:0:0:0)
$(error RESIDENT_ZERO_BSS requires production N64/GCC/G16, LTO0, GCC_PROFILE0, capture0, collision0)
endif
RESIDENT_ZERO_BSS_BUILD_SUFFIX := _resident_zero_bss
endif

COMPRESS ?= lz4t
$(eval $(call validate-option,COMPRESS,lz4t))
DEFINES += LZ4T=1

# Whether to hide commands or not
VERBOSE ?= 0
ifeq ($(VERBOSE),0)
  V := @
endif

# Whether to colorize build messages
COLOR ?= 1

#==============================================================================#
# Universal Dependencies                                                       #
#==============================================================================#

TOOLS_DIR := tools


# (This is a bit hacky, but a lot of rules implicitly depend
# on tools and assets, and we use directory globs further down
# in the makefile that we want should cover assets.)

PYTHON := python3

ifeq ($(QUALITY_CONFIG_ONLY)$(DRY_RUN),)

  # Extract assets if necessary
  NOEXTRACT ?= 0
  ifeq ($(NOEXTRACT),0)
    # Parse-time subprocesses cannot inherit the recursive build's jobserver descriptors.
    DUMMY != MAKEFLAGS="$(filter-out -j% --jobserver-auth=% --jobserver-fds=%,$(MAKEFLAGS))" \
      $(PYTHON) tools/extract_assets.py >&2 || echo FAIL
    ifeq ($(DUMMY),FAIL)
      $(error Failed to extract assets from found baseroms)
    endif
  endif

  # Check tools serially during parsing; default builds prepare them in parallel.
  $(info Building tools...)
  DUMMY != MAKEFLAGS="$(filter-out -j% --jobserver-auth=% --jobserver-fds=%,$(MAKEFLAGS))" \
    "$(MAKE)" -s -C $(TOOLS_DIR) >&2 || echo FAIL
    ifeq ($(DUMMY),FAIL)
      $(error Failed to build tools)
    endif

  # Clone any needed submodules
  ifeq ($(LIBPL),1)
    ifeq ($(wildcard $(LIBPL_DIR)/*.h),)
      $(info Cloning libpl submodule...)
      DUMMY != git submodule update --init $(LIBPL_DIR) > /dev/null || echo FAIL
      ifeq ($(DUMMY),FAIL)
        $(error Failed to clone libpl submodule)
      endif
    endif
  endif

  $(info Building ROM...)

endif


#==============================================================================#
# Target Executable and Sources                                                #
#==============================================================================#

BUILD_DIR_BASE := build
# Both guarded profiles and zero-initialized BSS are standard for N64 builds.
# Keep separate caches when any of those settings is disabled.
ifeq ($(filter 0,$(RENDERER_PROFILE) $(MATH_PROFILE) $(RESIDENT_ZERO_BSS)),)
  BUILD_DIR := $(BUILD_DIR_BASE)/$(if $(filter 1,$(USE_DEBUG)),debug,release)
  BUILD_DIR := $(BUILD_DIR)$(AUDIO_BUILD_SUFFIX)$(PERFORMANCE_BUILD_SUFFIX)$(RAM_BUILD_SUFFIX)
else
  BUILD_DIR := $(BUILD_DIR_BASE)/$(VERSION)_$(CONSOLE)$(AUDIO_BUILD_SUFFIX)$(PERFORMANCE_BUILD_SUFFIX)
  BUILD_DIR := $(BUILD_DIR)$(ENGINE_LTO_BUILD_SUFFIX)$(ENGINE_G16_BUILD_SUFFIX)$(GCC_PROFILE_BUILD_SUFFIX)
  BUILD_DIR := $(BUILD_DIR)$(RENDERER_PROFILE_BUILD_SUFFIX)$(MATH_PROFILE_BUILD_SUFFIX)
  BUILD_DIR := $(BUILD_DIR)$(RESIDENT_ZERO_BSS_BUILD_SUFFIX)$(RAM_BUILD_SUFFIX)$(DEBUG_BUILD_SUFFIX)
endif
BUILD_DIR := $(BUILD_DIR)$(APLAY_BUILD_SUFFIX)$(RNG_BUILD_SUFFIX)
ifneq ($(GRUCODE),f3dzex)
  BUILD_DIR := $(BUILD_DIR)_$(GRUCODE)
endif
ifneq ($(TEXT_ENGINE),none)
  BUILD_DIR := $(BUILD_DIR)_$(TEXT_ENGINE)
endif
ifneq ($(LIBGCCDIR),divbreak)
  BUILD_DIR := $(BUILD_DIR)_$(LIBGCCDIR)
endif
ifeq ($(UNF),1)
  BUILD_DIR := $(BUILD_DIR)_unf
endif
ifeq ($(ISVPRINT),1)
  BUILD_DIR := $(BUILD_DIR)_isv
endif
ifeq ($(LIBPL),1)
  BUILD_DIR := $(BUILD_DIR)_libpl
endif
ROM            := $(BUILD_DIR)/$(TARGET_STRING).z64
ELF            := $(BUILD_DIR)/$(TARGET_STRING).elf
LD_SCRIPT      := make/sm64.ld
SOUND_BIN_DIR  := $(BUILD_DIR)/sound
TEXTURE_DIR    := textures
ACTOR_DIR      := actors

# wildcard follows the host locale. Sort each group by byte value before
# linking, preserving the directory and segment order specified below.
sorted-wildcard = $(sort $(wildcard $(1)))
LEVEL_DIRS     := $(patsubst levels/%,%,$(dir $(call sorted-wildcard,levels/*/header.h)))

# Directories containing source files
SRC_DIRS += src/boot src/game src/engine src/audio src/menu src/buffers src/debugger lib/librtc actors levels bin src assets asm lib sound
GODDARD_SRC_DIRS := src/goddard src/goddard/dynlists
BIN_DIRS := bin

# File dependencies and variables for specific files
include make/segments.mk
include textures/lossless_ci.mk

# Source code files
LEVEL_C_FILES     := $(call sorted-wildcard,levels/*/leveldata.c) $(call sorted-wildcard,levels/*/script.c) $(call sorted-wildcard,levels/*/geo.c)
C_FILES           := $(foreach dir,$(SRC_DIRS),$(call sorted-wildcard,$(dir)/*.c)) $(LEVEL_C_FILES)
CPP_FILES         := $(foreach dir,$(SRC_DIRS),$(call sorted-wildcard,$(dir)/*.cpp))
GODDARD_C_FILES   := $(foreach dir,$(GODDARD_SRC_DIRS),$(call sorted-wildcard,$(dir)/*.c))
S_FILES           := $(foreach dir,$(SRC_DIRS),$(call sorted-wildcard,$(dir)/*.s))
GENERATED_C_FILES := $(BUILD_DIR)/assets/mario_anim_data.c $(BUILD_DIR)/assets/demo_data.c

# Ignore all .inc.c files
C_FILES           := $(filter-out %.inc.c,$(C_FILES))

# Sound files
SOUND_BANK_FILES    := $(wildcard sound/sound_banks/*.json)
SOUND_SAMPLE_DIRS   := $(wildcard sound/samples/*)
SOUND_SAMPLE_AIFFS  := $(foreach dir,$(SOUND_SAMPLE_DIRS),$(wildcard $(dir)/*.aiff))
SOUND_SAMPLE_TABLES := $(foreach file,$(SOUND_SAMPLE_AIFFS),$(BUILD_DIR)/$(file:.aiff=.table))
SOUND_SAMPLE_AIFCS  := $(foreach file,$(SOUND_SAMPLE_AIFFS),$(BUILD_DIR)/$(file:.aiff=.aifc))
SOUND_SEQUENCE_DIRS := sound/sequences sound/sequences/$(VERSION)
# all .m64 files in SOUND_SEQUENCE_DIRS, plus all .m64 files that are generated from .s files in SOUND_SEQUENCE_DIRS
SOUND_SEQUENCE_FILES := \
  $(foreach dir,$(SOUND_SEQUENCE_DIRS),\
    $(call sorted-wildcard,$(dir)/*.m64) \
    $(foreach file,$(call sorted-wildcard,$(dir)/*.s),$(BUILD_DIR)/$(file:.s=.m64)) \
  )

# Object files
O_FILES := $(foreach file,$(C_FILES),$(BUILD_DIR)/$(file:.c=.o)) \
           $(foreach file,$(CPP_FILES),$(BUILD_DIR)/$(file:.cpp=.o)) \
           $(foreach file,$(S_FILES),$(BUILD_DIR)/$(file:.s=.o)) \
           $(foreach file,$(GENERATED_C_FILES),$(file:.c=.o))

# Keep original objects for compilation/dependencies, and replace only the
# resident C inputs at final link. SDK, audio, assembly and overlays stay native.
LINK_O_FILES := $(filter-out $(COURSE_TEXTURE_GROUPS:%=$(BUILD_DIR)/bin/%.o),$(O_FILES))
ifeq ($(ENGINE_LTO),1)
  ENGINE_LTO_C_FILES := $(filter src/game/%.c src/engine/%.c,$(C_FILES))
  ENGINE_LTO_O_FILES := $(addprefix $(BUILD_DIR)/,$(ENGINE_LTO_C_FILES:.c=.o))
  ENGINE_LTO_OBJECT := $(BUILD_DIR)/engine_lto.o
  LINK_O_FILES := $(filter-out $(ENGINE_LTO_O_FILES),$(LINK_O_FILES)) $(ENGINE_LTO_OBJECT)
endif

GODDARD_O_FILES := $(foreach file,$(GODDARD_C_FILES),$(BUILD_DIR)/$(file:.c=.o))

# Automatic dependency files
LINKER_SCRIPTS := $(BUILD_DIR)/$(LD_SCRIPT) $(BUILD_DIR)/make/sm64_prelim.ld
DEP_FILES := $(O_FILES:.o=.d) $(GODDARD_O_FILES:.o=.d) $(AREA_DATA:%=%.d) $(LINKER_SCRIPTS:%=%.d)
DEP_FILES += $(JRB_ACTOR_OBJECTS:.o=.d) $(BUILD_DIR)/levels/ending/bunny.d

# A cached object without its dependency file cannot notice included model or
# texture changes. Regenerate missing depfiles for objects and linker scripts.
DEP_TRACKED_OBJECTS := $(O_FILES) $(GODDARD_O_FILES) $(AREA_DATA:%=%.o) $(JRB_ACTOR_OBJECTS) $(BUILD_DIR)/levels/ending/bunny.o
include actors/course_banks.mk
MISSING_DEP_TARGETS := $(foreach obj,$(DEP_TRACKED_OBJECTS),$(if $(wildcard $(obj:.o=.d)),,$(obj)))
MISSING_DEP_TARGETS += $(foreach script,$(LINKER_SCRIPTS),$(if $(wildcard $(script).d),,$(script)))
ifneq ($(strip $(MISSING_DEP_TARGETS)),)
$(MISSING_DEP_TARGETS): force_missing_dependencies
.PHONY: force_missing_dependencies
force_missing_dependencies:
endif

#==============================================================================#
# Compiler Options                                                             #
#==============================================================================#

ifneq ($(strip $(N64_TOOLCHAIN_PREFIX)),)
# The workspace pins its default compiler; command-line CROSS overrides allow comparisons.
CROSS := $(N64_TOOLCHAIN_PREFIX)
else ifeq ($(QUALITY_CONFIG_ONLY),)
CROSS := $(call find-mips-toolchain)
else
CROSS := mips-linux-gnu-
endif

LIBRARIES := nustd goddard

LINK_LIBRARIES = $(foreach i,$(LIBRARIES),-l$(i))

export LD_LIBRARY_PATH=./tools

AS        := $(CROSS)as
CC := $(CROSS)gcc
CXX := $(CROSS)g++
$(BUILD_DIR)/actors/%.o: OPT_FLAGS := -Ofast -mlong-calls
$(BUILD_DIR)/levels/%.o: OPT_FLAGS := -Ofast -mlong-calls

GCC_PROFILE_LIB :=
ifeq ($(GCC_PROFILE),1)
  GCC_PROFILE_LIB := $(shell $(CC) -march=vr4300 -mabi=32 -mhard-float -print-file-name=libgcov.a)
  ifeq ($(wildcard $(GCC_PROFILE_LIB)),)
    $(error GCC_PROFILE cannot locate the matching o32 libgcov.a)
  endif
  # Start with one gameplay-thread collision unit; exporter remains native.
  $(BUILD_DIR)/src/engine/surface_collision.o: private CFLAGS += -fprofile-arcs -ftest-coverage -fprofile-info-section -fprofile-abs-path
  $(BUILD_DIR)/src/game/gcc_profile.o: private CFLAGS += -isystem $(dir $(GCC_PROFILE_LIB))../include
endif

ARCH := $(shell uname -p)

# Prefer the linker from the selected cross-toolchain. Keep host-specific fallbacks.
ifneq ($(call find-command,$(CROSS)ld),)
  LD := $(CROSS)ld
else ifeq ($(ARCH), arm)
  LD := tools/mips64-elf-ld-arm
else
  LD := tools/mips64-elf-ld
endif
AR        := $(CROSS)ar
OBJDUMP   := $(CROSS)objdump
OBJCOPY   := $(CROSS)objcopy
ADDR2LINE := addr2line

ifeq ($(QUALITY_CONFIG_ONLY),)
ifeq ($(LD), tools/mips64-elf-ld)
  ifeq ($(shell ls -la tools/mips64-elf-ld | awk '{print $1}' | grep x),)
    $(warning [ERROR]: A required file in this repository is no longer executable.)
    $(error *    Please run: 'chmod +x tools/mips64-elf-ld', then run `make` again)
  endif
endif
endif

ifeq ($(TARGET_N64),1)
  TARGET_CFLAGS := -nostdinc -DTARGET_N64 -D_LANGUAGE_C
  CC_CFLAGS := -fno-builtin
endif

INCLUDE_DIRS += include $(BUILD_DIR) $(BUILD_DIR)/include src .
ifeq ($(TARGET_N64),1)
  INCLUDE_DIRS += include/libc
endif

C_DEFINES := $(foreach d,$(DEFINES),-D$(d))
DEF_INC_CFLAGS := $(foreach i,$(INCLUDE_DIRS),-I$(i)) $(C_DEFINES)

# Use the production GCC toolchain for preprocessing as well as compilation.
CPP := $(CROSS)gcc
CPPFLAGS := -E -P -x c -Wno-trigraphs $(DEF_INC_CFLAGS)

ifneq ($(DRY_RUN),)
ifeq ($(QUALITY_CONFIG_ONLY),)
# Included makefiles are rebuilt even under -n; read the rules without creating a file.
DRY_LEVEL_RULES := $(shell $(CPP) $(CPPFLAGS) $(VERSION_CFLAGS) -I . levels/level_rules.mk)
ifneq ($(.SHELLSTATUS),0)
  $(error Failed to inspect level make rules)
endif
$(eval $(DRY_LEVEL_RULES))
endif
endif

# C compiler options
ifneq ($(strip $(RNG_SEED)),)
  $(BUILD_DIR)/src/game/game_init.o: private CFLAGS += -DRNG_SEED=$(RNG_SEED)u
endif
SMALL_DATA_THRESHOLD := 0
CFLAGS = -std=gnu17 -G $(SMALL_DATA_THRESHOLD) $(OPT_FLAGS) $(TARGET_CFLAGS) $(MIPSISET) $(DEF_INC_CFLAGS)
ifeq ($(QUALITY_CLANG),0)
  CFLAGS += -mno-shared -march=vr4300 -mfix4300 -mabi=32 -mhard-float -mdivide-breaks -fno-stack-protector -fno-common -fno-zero-initialized-in-bss -fno-PIC -mno-abicalls -fno-strict-aliasing -fno-inline-functions -ffreestanding -fwrapv -Wall -Wextra
  CFLAGS += -Wno-missing-braces
  # Fold eligible side-effect-free boolean operations without a short-circuit branch.
  CFLAGS += --param=logical-op-non-short-circuit=1
  # Recompile all affected C/C++ objects when these global settings change.
  COMPILER_FLAG_O_FILES := $(addprefix $(BUILD_DIR)/,$(C_FILES:.c=.o) $(CPP_FILES:.cpp=.o)) $(GODDARD_O_FILES) $(GENERATED_C_FILES:.c=.o)
  $(COMPILER_FLAG_O_FILES): Makefile
else
  # Clang flags are only returned by the read-only quality-flags target.
  CFLAGS += -mfpxx -target mips -mabi=32 -G 0 -mhard-float -fomit-frame-pointer -fno-stack-protector -fno-common -I include -I src/ -I $(BUILD_DIR)/include -fno-PIC -mno-abicalls -fno-strict-aliasing -fno-inline-functions -ffreestanding -fwrapv -Wall -Wextra
  CFLAGS += -Wno-missing-braces
endif
ASMFLAGS = -G 0 $(OPT_FLAGS) $(TARGET_CFLAGS) -mips3 $(DEF_INC_CFLAGS) -mno-shared -march=vr4300 -mfix4300 -mabi=32 -mhard-float -mdivide-breaks -fno-stack-protector -fno-common -fno-zero-initialized-in-bss -fno-PIC -mno-abicalls -fno-strict-aliasing -fno-inline-functions -ffreestanding -fwrapv -Wall -Wextra

ifeq ($(ENGINE_G16),1)
  ENGINE_G16_C_FILES := $(filter src/game/%.c src/engine/%.c,$(C_FILES))
  ENGINE_G16_O_FILES := $(addprefix $(BUILD_DIR)/,$(ENGINE_G16_C_FILES:.c=.o))
  $(ENGINE_G16_O_FILES): SMALL_DATA_THRESHOLD := 16
  $(ENGINE_G16_O_FILES): CFLAGS += -DENGINE_SMALL_DATA=1
  $(ENGINE_G16_O_FILES): CFLAGS += -mframe-header-opt
  # Keep resident function entries aligned to the 32-byte instruction-cache line.
  $(ENGINE_G16_O_FILES): CFLAGS += -fmin-function-alignment=32
  ifeq ($(RESIDENT_ZERO_BSS),1)
    $(ENGINE_G16_O_FILES): CFLAGS += -fzero-initialized-in-bss
  endif
  # Recompile resident objects when these compiler settings change.
  $(ENGINE_G16_O_FILES): Makefile

  # Match the bank expected by resident extern references without changing
  # boot/audio code to GP-relative addressing.
  GP_PROVIDER_C_FILES := $(filter src/boot/%.c src/audio/%.c,$(C_FILES))
  GP_PROVIDER_O_FILES := $(addprefix $(BUILD_DIR)/,$(GP_PROVIDER_C_FILES:.c=.o))
  $(GP_PROVIDER_O_FILES): SMALL_DATA_THRESHOLD := 16
  $(GP_PROVIDER_O_FILES): CFLAGS += -mno-gpopt
  $(GP_PROVIDER_O_FILES): Makefile
endif

ifneq ($(filter 1 auto,$(RENDERER_PROFILE)),)
RENDERER_PROFILE_O := $(BUILD_DIR)/src/game/rendering_graph_node.o
RENDERER_PROFILE_D := $(BUILD_DIR)/src/game/rendering_graph_node.d
RENDERER_PROFILE_STAMP := $(BUILD_DIR)/renderer-feedback/guard.sha256
# Keep the authenticated profile and manifest together in the source package.
RENDERER_PROFILE_HELPER := tools/renderer_profile_guard.py
RENDERER_PROFILE_INPUT := tools/renderer_profile/rendering_graph_node.gcda
RENDERER_PROFILE_MANIFEST := tools/renderer_profile/manifest$(if $(filter 1,$(USE_DEBUG)),-debug,)$(if $(filter 1,$(RESIDENT_ZERO_BSS)),-bss,).json
RENDERER_PROFILE_FLAGS := -fbranch-probabilities -fprofile-partial-training -fno-profile-correction -Werror=missing-profile -Werror=coverage-mismatch -dumpbase build/renderer-feedback/rendering_graph_node.c -dumpbase-ext .c
# Expand here to retain the renderer target's production flags.
RENDERER_PROFILE_ARGS = -c $(CFLAGS) $(RENDERER_PROFILE_FLAGS) -MMD -MP -MF $(RENDERER_PROFILE_D) -o $(RENDERER_PROFILE_O) src/game/rendering_graph_node.c
RENDERER_PROFILE_GUARD = $(PYTHON) $(RENDERER_PROFILE_HELPER) --root . --manifest $(RENDERER_PROFILE_MANIFEST) --profile $(RENDERER_PROFILE_INPUT) --compiler $(CROSS)gcc $(if $(filter auto,$(RENDERER_PROFILE)),--fallback)
# Automatic mode also handles absent optional feedback files through the guard.
RENDERER_PROFILE_PREREQUISITES := $(if $(filter auto,$(RENDERER_PROFILE)),$(wildcard $(RENDERER_PROFILE_INPUT) $(RENDERER_PROFILE_MANIFEST)),$(RENDERER_PROFILE_INPUT) $(RENDERER_PROFILE_MANIFEST))
.PHONY: renderer_profile_guard_force
renderer_profile_guard_force:
$(RENDERER_PROFILE_STAMP): renderer_profile_guard_force $(RENDERER_PROFILE_PREREQUISITES) $(RENDERER_PROFILE_HELPER) Makefile src/game/rendering_graph_node.c
	$(V)$(RENDERER_PROFILE_GUARD) --stamp $(RENDERER_PROFILE_STAMP) -- $(RENDERER_PROFILE_ARGS)
# A stable stamp avoids recompiling after unchanged validation.
$(RENDERER_PROFILE_O): src/game/rendering_graph_node.c $(RENDERER_PROFILE_STAMP)
	$(call print,Compiling:,src/game/rendering_graph_node.c,$@)
	$(V)$(RENDERER_PROFILE_GUARD) --compile -- $(RENDERER_PROFILE_ARGS)
endif


ifneq ($(filter 1 auto,$(MATH_PROFILE)),)
MATH_PROFILE_O := $(BUILD_DIR)/src/engine/math_util.o
MATH_PROFILE_D := $(BUILD_DIR)/src/engine/math_util.d
MATH_PROFILE_STAMP := $(BUILD_DIR)/math-feedback/guard.sha256
# Keep the authenticated profile and manifest together in the source package.
MATH_PROFILE_HELPER := tools/math_profile_guard.py
MATH_PROFILE_INPUT := tools/math_profile/math_util.gcda
MATH_PROFILE_MANIFEST := tools/math_profile/manifest$(if $(filter 1,$(USE_DEBUG)),-debug,)$(if $(filter 1,$(RESIDENT_ZERO_BSS)),-bss,).json
MATH_PROFILE_FLAGS := -fbranch-probabilities -fprofile-partial-training -fno-profile-correction -Werror=missing-profile -Werror=coverage-mismatch -dumpbase build/math-feedback/math_util.c -dumpbase-ext .c
# Expand here to retain the math target's production flags.
MATH_PROFILE_ARGS = -c $(CFLAGS) $(MATH_PROFILE_FLAGS) -MMD -MP -MF $(MATH_PROFILE_D) -o $(MATH_PROFILE_O) src/engine/math_util.c
MATH_PROFILE_GUARD = $(PYTHON) $(MATH_PROFILE_HELPER) --root . --manifest $(MATH_PROFILE_MANIFEST) --profile $(MATH_PROFILE_INPUT) --compiler $(CROSS)gcc $(if $(filter auto,$(MATH_PROFILE)),--fallback)
MATH_PROFILE_PREREQUISITES := $(if $(filter auto,$(MATH_PROFILE)),$(wildcard $(MATH_PROFILE_INPUT) $(MATH_PROFILE_MANIFEST)),$(MATH_PROFILE_INPUT) $(MATH_PROFILE_MANIFEST))
.PHONY: math_profile_guard_force
math_profile_guard_force:
$(MATH_PROFILE_STAMP): math_profile_guard_force $(MATH_PROFILE_PREREQUISITES) $(MATH_PROFILE_HELPER) Makefile src/engine/math_util.c
	$(V)$(MATH_PROFILE_GUARD) --stamp $(MATH_PROFILE_STAMP) -- $(MATH_PROFILE_ARGS)
# A stable stamp avoids recompiling after unchanged validation.
$(MATH_PROFILE_O): src/engine/math_util.c $(MATH_PROFILE_STAMP)
	$(call print,Compiling:,src/engine/math_util.c,$@)
	$(V)$(MATH_PROFILE_GUARD) --compile -- $(MATH_PROFILE_ARGS)
endif


ifeq ($(ENGINE_LTO),1)
  $(ENGINE_LTO_O_FILES): CFLAGS += -flto=1 -fno-fat-lto-objects
  # Apply shared safety/size flags at pre-link, retaining per-unit compile profiles.
  $(ENGINE_LTO_OBJECT): private OPT_FLAGS = $(DEFAULT_OPT_FLAGS) $(SAFETY_OPT_FLAGS) -ffunction-sections -fdata-sections
  $(ENGINE_LTO_OBJECT): $(ENGINE_LTO_O_FILES) Makefile
	$(call print,Pre-linking resident engine LTO:,$@)
	$(V)$(CC) $(CFLAGS) -flto=1 -flto-partition=balanced -flinker-output=nolto-rel -r -nostdlib -no-pie -Wl,--build-id=none -o $@ $(ENGINE_LTO_O_FILES)
endif

ASFLAGS     := -march=vr4300 -mabi=32 $(foreach i,$(INCLUDE_DIRS),-I$(i)) $(foreach d,$(DEFINES),--defsym $(d))
RSPASMFLAGS := $(foreach d,$(DEFINES),-definelabel $(subst =, ,$(d)))

# C preprocessor flags

#==============================================================================#
# Miscellaneous Tools                                                          #
#==============================================================================#

# N64 tools
LZ4TPACK              := $(TOOLS_DIR)/lz4tpack
FILESIZER             := $(TOOLS_DIR)/filesizer
N64CKSUM              := $(TOOLS_DIR)/n64cksum
N64GRAPHICS           := $(TOOLS_DIR)/n64graphics
TEXTCONV              := $(TOOLS_DIR)/textconv
AIFF_EXTRACT_CODEBOOK := $(TOOLS_DIR)/aiff_extract_codebook
VADPCM_ENC            := $(TOOLS_DIR)/vadpcm_enc
EXTRACT_DATA_FOR_MIO  := $(TOOLS_DIR)/extract_data_for_mio
SKYCONV               := $(TOOLS_DIR)/skyconv
FIXLIGHTS_PY          := $(TOOLS_DIR)/fixlights.py
FLIPS                 := $(TOOLS_DIR)/flips
# Use the system installed armips if available. Otherwise use the one provided with this repository.
ifneq (,$(call find-command,armips))
  RSPASM              := armips
else
  RSPASM              := $(TOOLS_DIR)/armips
endif

ifneq (,$(call find-command,wslview))
    EMULATOR = "/mnt/c/Program Files (x86)/parallel-launcher/parallel-launcher.exe"
    UNFLOADER_PLATFORM := windows
    UNFLOADER_EXEC = $(LOADER_DIR)/UNFLoader.exe
else
    EMULATOR = parallel-launcher
    UNFLOADER_PLATFORM := linux
    UNFLOADER_EXEC = $(LOADER_DIR)/UNFLoader
endif

EMU_FLAGS =

# WSL users can keep UNFLoader on the Windows drive. The file contains the directory only.
LOADER_DIR_FILE_SPECIFICATION_PATH = $(HOME)/.local/share/HackerSM64/UNFLoader-dir.txt
LOADER_DIR := $(or $(file <$(LOADER_DIR_FILE_SPECIFICATION_PATH)),./$(TOOLS_DIR))
# Escape spaces in Make's target list, leaving the actual path intact for the shell.
space := $(subst ,, )
UNFLOADER_TARGET := $(subst $(space),\ ,$(UNFLOADER_EXEC))

SHA1SUM = sha1sum
PRINT = printf

ifeq ($(COLOR),1)
NO_COL  := \033[0m
RED     := \033[0;31m
GREEN   := \033[0;32m
BLUE    := \033[0;34m
YELLOW  := \033[0;33m
BLINK   := \033[32;5m
endif

# For non-IDO, use objcopy instead of extract_data_for_mio
ifneq ($(COMPILER),ido)
  EXTRACT_DATA_FOR_MIO := $(OBJCOPY) -O binary --only-section=.data
endif

# Common build print status function
define print
  @$(PRINT) "$(GREEN)$(1) $(YELLOW)$(2)$(GREEN) -> $(BLUE)$(3)$(NO_COL)\n"
endef

#==============================================================================#
# Main Targets                                                                 #
#==============================================================================#

all: $(ROM)
	@$(SHA1SUM) $(ROM)
	@$(PRINT) "${BLINK}Build succeeded.\n$(NO_COL)"
	@$(PRINT) "==== Build Options ====$(NO_COL)\n"
	@$(PRINT) "${GREEN}Version:        $(BLUE)$(VERSION)$(NO_COL)\n"
	@$(PRINT) "${GREEN}Microcode:      $(BLUE)$(GRUCODE)$(NO_COL)\n"
	@$(PRINT) "${GREEN}Console:        $(BLUE)$(CONSOLE)$(NO_COL)\n"

clean:
	$(RM) -r $(BUILD_DIR_BASE)

rebuildtools:
	"$(MAKE)" -C tools distclean
	"$(MAKE)" -C tools

distclean: clean
	$(PYTHON) tools/extract_assets.py --clean
	"$(MAKE)" -C $(TOOLS_DIR) clean

test: $(ROM)
	$(EMULATOR) $(EMU_FLAGS) $<

test-pj64: $(ROM)
	wine ~/Desktop/new64/Project64.exe $<
# someone2639

$(UNFLOADER_TARGET):
	@$(PRINT) "Downloading latest UNFLoader...$(NO_COL)\n"
	$(PYTHON) $(TOOLS_DIR)/get_latest_unfloader.py "$(LOADER_DIR)" --platform $(UNFLOADER_PLATFORM)

load: $(ROM) $(UNFLOADER_TARGET)
	"$(UNFLOADER_EXEC)" -r "$<"

unf: $(ROM) $(UNFLOADER_TARGET)
	"$(UNFLOADER_EXEC)" -d -r "$<"

libultra: $(BUILD_DIR)/libultra.a

patch: $(ROM)
  ifeq ($(shell uname), Darwin)
    ifeq ($(MAKECMDGOALS), patch)
      $(error "The 'make patch' command is not supported on macOS.")
    endif
  else
	  $(FLIPS) --create --bps "$$($(PYTHON) tools/detect_baseroms.py $(VERSION))" "$(ROM)" "$(BUILD_DIR)/$(TARGET_STRING).bps"
  endif

# Extra object file dependencies
$(BUILD_DIR)/asm/ipl3.o:              $(IPL3_RAW_FILES)
$(BUILD_DIR)/src/game/fasttext.o:     $(FASTTEXT_TEXTURE_C_FILES)
$(BUILD_DIR)/src/debugger/crash_screen.o: $(CRASH_TEXTURE_C_FILES)
$(BUILD_DIR)/src/game/version.o:      $(BUILD_DIR)/src/game/version_data.h
$(BUILD_DIR)/lib/aspMain.o:           $(BUILD_DIR)/rsp/audio.bin $(BUILD_DIR)/rsp/audio_data.bin
$(SOUND_BIN_DIR)/sound_data.o:        $(SOUND_BIN_DIR)/sound_data.ctl $(SOUND_BIN_DIR)/sound_data.tbl $(SOUND_BIN_DIR)/sequences.bin $(SOUND_BIN_DIR)/bank_sets sound/pcm/dunkey_pause.s16be sound/pcm/dunkey_pause_30k.s16be sound/pcm/yoshi_coin_cake.s16be sound/pcm/yoshi_coin_cake_30k.s16be
$(SOUND_BIN_DIR)/sound_data.o: sound/pcm/simpleflips_scream.s16be sound/pcm/simpleflips_scream_30k.s16be
$(BUILD_DIR)/levels/scripts.o:        $(BUILD_DIR)/include/level_headers.h

$(CRASH_TEXTURE_C_FILES): TEXTURE_ENCODING := u32

TEXT_DIRS := text
$(BUILD_DIR)/bin/segment2.o: $(BUILD_DIR)/text/encoded_text.inc.c
$(BUILD_DIR)/src/game/dialog_rom.o: $(BUILD_DIR)/text/encoded_dialogs.inc.c

ifeq ($(VERSION),us)
HUD_TIMER_ATLAS := $(BUILD_DIR)/textures/segment2/hud_timer_atlas.inc.h
HUD_TIMER_GLYPH_INCLUDES := $(addprefix $(BUILD_DIR)/,$(shell $(PYTHON) tools/hud_timer_atlas.py --inputs))
$(BUILD_DIR)/bin/segment2.o $(BUILD_DIR)/src/game/game_timing_runtime.o: $(HUD_TIMER_ATLAS)
$(HUD_TIMER_ATLAS): tools/hud_timer_atlas.py src/game/ingame_menu.c $(HUD_TIMER_GLYPH_INCLUDES)
	$(call print,Generating:,$<,$@)
	$(V)$(PYTHON) $^ $@
endif

$(BUILD_DIR)/src/usb/usb.o: OPT_FLAGS := $(GENERATE_DWARF) -O0
$(BUILD_DIR)/src/usb/usb.o: CFLAGS += -Wno-unused-variable -Wno-sign-compare -Wno-unused-function
$(BUILD_DIR)/src/usb/debug.o: OPT_FLAGS := $(GENERATE_DWARF) -O0
# File specific opt flags
$(BUILD_DIR)/src/audio/heap.o:          OPT_FLAGS := $(GENERATE_DWARF) $(GENERAL_OPTIMIZATION_LEVEL) -fno-jump-tables
$(BUILD_DIR)/src/audio/synthesis.o:     OPT_FLAGS := $(GENERATE_DWARF) $(GENERAL_OPTIMIZATION_LEVEL) -fno-jump-tables

$(BUILD_DIR)/src/engine/surface_collision.o:  OPT_FLAGS := $(COLLISION_OPT_FLAGS)
$(BUILD_DIR)/src/engine/math_util.o:          OPT_FLAGS := $(MATH_UTIL_OPT_FLAGS)
$(BUILD_DIR)/src/game/rendering_graph_node.o: OPT_FLAGS := $(GRAPH_NODE_OPT_FLAGS)

# $(info OPT_FLAGS:            $(OPT_FLAGS))
# $(info COLLISION_OPT_FLAGS:  $(COLLISION_OPT_FLAGS))
# $(info MATH_UTIL_OPT_FLAGS:  $(MATH_UTIL_OPT_FLAGS))
# $(info GRAPH_NODE_OPT_FLAGS: $(GRAPH_NODE_OPT_FLAGS))

ALL_DIRS := $(BUILD_DIR) $(addprefix $(BUILD_DIR)/,$(SRC_DIRS) $(GODDARD_SRC_DIRS) $(ULTRA_BIN_DIRS) $(BIN_DIRS) $(TEXTURE_DIRS) $(TEXT_DIRS) $(SOUND_SAMPLE_DIRS) $(addprefix levels/,$(LEVEL_DIRS)) make rsp include) $(SOUND_BIN_DIR) $(SOUND_BIN_DIR)/sequences/$(VERSION)

# Make sure build directory exists before compiling anything
ifeq ($(QUALITY_CONFIG_ONLY)$(DRY_RUN),)
DUMMY != mkdir -p $(ALL_DIRS)
ifneq ($(.SHELLSTATUS),0)
  $(error Failed to create build directories)
endif
endif

$(BUILD_DIR)/src/menu/file_select.o: $(BUILD_DIR)/include/text_strings.h
$(BUILD_DIR)/src/menu/star_select.o: $(BUILD_DIR)/include/text_strings.h
$(BUILD_DIR)/src/game/ingame_menu.o: $(BUILD_DIR)/include/text_strings.h
$(BUILD_DIR)/src/game/hud.o:         $(BUILD_DIR)/include/text_strings.h
INPUT_DISPLAY_TEXTURES := $(wildcard textures/segment2/input_display_*.rgba16.png)
$(BUILD_DIR)/src/game/input_display.o: $(addprefix $(BUILD_DIR)/,$(INPUT_DISPLAY_TEXTURES:.png=.inc.c))



#==============================================================================#
# Texture Generation                                                           #
#==============================================================================#
TEXTURE_ENCODING := u8

include textures/bowser_explosion.mk

define convert_texture
$$(BUILD_DIR)/%$(1).inc.c: %$(1).png $$(N64GRAPHICS)
	$$(call print,Converting:,$$<,$$@)
	$$(V)$$(N64GRAPHICS) -s $$(TEXTURE_ENCODING) -i $$@ -g $$< $(2)
$$(BUILD_DIR)/%$(1).preswap.inc.c: %$(1).preswap.png $$(N64GRAPHICS)
	$$(call print,Converting:,$$<,$$@)
	$$(V)$$(N64GRAPHICS) -s $$(TEXTURE_ENCODING) -i $$@ -g $$< $(2) -S
endef

$(eval $(call convert_texture,,-f $$(lastword ,$$(subst ., ,$$*))))
$(eval $(call convert_texture,.ci4_rgba16,-p $$(patsubst %.inc.c,%.pal,$$@) -f ci4 -c rgba16))
$(eval $(call convert_texture,.ci8_rgba16,-p $$(patsubst %.inc.c,%.pal,$$@) -f ci8 -c rgba16))
$(eval $(call convert_texture,.ci4_ia16,-p $$(patsubst %.inc.c,%.pal,$$@) -f ci4 -c ia16))
$(eval $(call convert_texture,.ci8_ia16,-p $$(patsubst %.inc.c,%.pal,$$@) -f ci8 -c ia16))
$(eval $(call convert_texture,.ci4,-p $$(patsubst %.ci4.inc.c,%.rgba16.pal,$$@) -f ci4 -c rgba16))
$(eval $(call convert_texture,.ci8,-p $$(patsubst %.ci8.inc.c,%.rgba16.pal,$$@) -f ci8 -c rgba16))

WATER_SPLASH_CI8 := $(foreach frame,0 1 2 3 4 5 6 7,$(BUILD_DIR)/actors/water_splash/water_splash_$(frame).ci8.inc.c $(BUILD_DIR)/actors/water_splash/water_splash_$(frame).ci8.pal)
# Repack long clips after extracting the original channels.
$(BUILD_DIR)/actors/group12.o: $(BUILD_DIR)/packed/bowser/anim_0604671C.inc.c $(BUILD_DIR)/packed/bowser/anim_06048200.inc.c $(BUILD_DIR)/packed/bowser/anim_0604A8E4.inc.c $(BUILD_DIR)/packed/bowser/anim_0604D184.inc.c $(BUILD_DIR)/packed/bowser/anim_06051C68.inc.c $(BUILD_DIR)/packed/bowser/anim_06052680.inc.c $(BUILD_DIR)/packed/bowser/anim_060534F4.inc.c $(BUILD_DIR)/packed/bowser/anim_06055984.inc.c $(BUILD_DIR)/packed/bowser/anim_06056774.inc.c $(BUILD_DIR)/packed/bowser/anim_06057678.inc.c
$(BUILD_DIR)/packed/bowser/%.inc.c: actors/bowser/anims/%.inc.c tools/pack_actor_animation.py
	$(V)$(PYTHON) tools/pack_actor_animation.py $< $@
$(BUILD_DIR)/packed/bowser/anim_0604671C.inc.c: assets/rom/generated/eee3803415f7cdd75bbc.inc.c assets/rom/generated/008fcb6384d02e55a8be.inc.c
$(BUILD_DIR)/packed/bowser/anim_06048200.inc.c: assets/rom/generated/6e7e2ef896c7971a85c1.inc.c assets/rom/generated/940017e939a4e709c17c.inc.c
$(BUILD_DIR)/packed/bowser/anim_0604A8E4.inc.c: assets/rom/generated/22c52ae01c47bb11e7d9.inc.c assets/rom/generated/a29651566a6991e0cbff.inc.c
$(BUILD_DIR)/packed/bowser/anim_0604D184.inc.c: assets/rom/generated/8713970268c98e70f385.inc.c assets/rom/generated/941539b7c475d6dc4708.inc.c
$(BUILD_DIR)/packed/bowser/anim_06051C68.inc.c: assets/rom/generated/3eae17cccd6a428d6feb.inc.c assets/rom/generated/ca9d993cd55170a6ac67.inc.c
$(BUILD_DIR)/packed/bowser/anim_06052680.inc.c: assets/rom/generated/bc1355c4ccd7a80c756d.inc.c assets/rom/generated/30920e1307215bb08777.inc.c
$(BUILD_DIR)/packed/bowser/anim_060534F4.inc.c: assets/rom/generated/82601c457e4812626711.inc.c assets/rom/generated/9670453ff62f66f959ca.inc.c
$(BUILD_DIR)/packed/bowser/anim_06055984.inc.c: assets/rom/generated/c62a184643745f329fe3.inc.c assets/rom/generated/f1ac70d5572a587a8f68.inc.c
$(BUILD_DIR)/packed/bowser/anim_06056774.inc.c: assets/rom/generated/f8056831f407d79d468d.inc.c assets/rom/generated/1c856eb835f64f45ce8e.inc.c
$(BUILD_DIR)/packed/bowser/anim_06057678.inc.c: assets/rom/generated/5aed2fed60dc0c190991.inc.c assets/rom/generated/c47ae724a549da573194.inc.c
$(BUILD_DIR)/actors/group14.o: $(BUILD_DIR)/packed/whomp/anim_060202DC.inc.c $(BUILD_DIR)/packed/whomp/anim_060209EC.inc.c
$(BUILD_DIR)/packed/whomp/%.inc.c: actors/whomp/anims/%.inc.c tools/pack_actor_animation.py
	$(V)$(PYTHON) tools/pack_actor_animation.py $< $@
$(BUILD_DIR)/packed/whomp/anim_060202DC.inc.c: assets/rom/generated/1add1041f968af2ac2d9.inc.c assets/rom/generated/4f557fcd4338eb6597e5.inc.c
$(BUILD_DIR)/packed/whomp/anim_060209EC.inc.c: assets/rom/generated/1ac0aaae15f8bc0c2767.inc.c assets/rom/generated/ac2a26e6a84f02554d1b.inc.c
$(BUILD_DIR)/actors/group3.o: $(BUILD_DIR)/packed/king_bobomb/anim_0500BDFC.inc.c $(BUILD_DIR)/packed/king_bobomb/anim_0500CFCC.inc.c $(BUILD_DIR)/packed/king_bobomb/anim_0500D5B0.inc.c $(BUILD_DIR)/packed/king_bobomb/anim_0500F078.inc.c $(BUILD_DIR)/packed/king_bobomb/anim_0500FE18.inc.c
$(BUILD_DIR)/packed/king_bobomb/%.inc.c: actors/king_bobomb/anims/%.inc.c tools/pack_actor_animation.py
	$(V)$(PYTHON) tools/pack_actor_animation.py $< $@
$(BUILD_DIR)/packed/king_bobomb/anim_0500BDFC.inc.c: assets/rom/generated/9fca9e066bf235dc2aa1.inc.c assets/rom/generated/933a4e1e0515b8dfd625.inc.c
$(BUILD_DIR)/packed/king_bobomb/anim_0500CFCC.inc.c: assets/rom/generated/eef737aa57df73a07b45.inc.c assets/rom/generated/c48b9a32a13a3fde9bc6.inc.c
$(BUILD_DIR)/packed/king_bobomb/anim_0500D5B0.inc.c: assets/rom/generated/51aad2b88fe1e5254d9d.inc.c assets/rom/generated/02e4288bce167fa4d86a.inc.c
$(BUILD_DIR)/packed/king_bobomb/anim_0500F078.inc.c: assets/rom/generated/a25295c9bbdadf6fc001.inc.c assets/rom/generated/70870bf6c8af57cae358.inc.c
$(BUILD_DIR)/packed/king_bobomb/anim_0500FE18.inc.c: assets/rom/generated/76266be4aa20bb8190d9.inc.c assets/rom/generated/2371d73642b91af74785.inc.c

PLUNGE_TEXTURES := $(BUILD_DIR)/actors/white_particle_small/plunge_textures.inc.c
$(BUILD_DIR)/actors/group0.o: $(WATER_SPLASH_CI8) $(PLUNGE_TEXTURES)

$(PLUNGE_TEXTURES): $(BUILD_DIR)/actors/white_particle_small/small_snow_particle.rgba16.inc.c tools/plunge_textures.py
	$(call print,Converting:,$<,$@)
	$(V)$(PYTHON) tools/plunge_textures.py $< $@

# Both outputs come from the existing RGBA16 source, without palette quantization.
$(BUILD_DIR)/actors/water_splash/%.ci8.inc.c $(BUILD_DIR)/actors/water_splash/%.ci8.pal &: actors/water_splash/%.rgba16.png $(N64GRAPHICS)
	$(call print,Converting:,$<,$@)
	$(V)$(N64GRAPHICS) -s $(TEXTURE_ENCODING) -i $(BUILD_DIR)/actors/water_splash/$*.ci8.inc.c -g $< -p $(BUILD_DIR)/actors/water_splash/$*.ci8.pal -f ci8 -c rgba16 -w 32 -h 64

# Convert image files to binary - used primarily for IPL3 "IA1" textures
$(BUILD_DIR)/%: %.png $(N64GRAPHICS)
	$(call print,Converting:,$<,$@)
	$(V)$(N64GRAPHICS) -s raw -i $@ -g $< -f $(lastword $(subst ., ,$@))


#==============================================================================#
# Compressed Segment Generation                                                #
#==============================================================================#

# Link segment file to resolve external labels
# HACKERSM64_DO: ideally this would be `-Trodata-segment=0x07000000` but that doesn't set the address
$(BUILD_DIR)/%.elf: $(BUILD_DIR)/%.o
	$(call print,Linking ELF file:,$<,$@)
	$(V)$(LD) -e 0 -Ttext=$(SEGMENT_ADDRESS) -Map $@.map -o $@ $<

$(BUILD_DIR)/actors/common1.elf: $(BUILD_DIR)/actors/common1.o $(BUILD_DIR)/actors/group0.elf
	$(call print,Linking ELF file:,$<,$@)
	$(V)$(LD) -e 0 -Ttext=$(SEGMENT_ADDRESS) -Map $@.map --just-symbols=$(word 2,$^) -o $@ $<

$(JRB_ACTOR_SOURCE_FILES) &: tools/jrb_actor_banks.py tools/course_actor_banks.py actors/group4.c actors/group13.c actors/common0.c
	$(call print,Preparing JRB actor banks:,$<,$(JRB_ACTOR_SOURCE_DIR))
	$(V)$(PYTHON) tools/jrb_actor_banks.py generate $(JRB_ACTOR_SOURCE_DIR)

$(JRB_ACTOR_OBJECTS): CFLAGS += -Iactors
$(JRB_ACTOR_OBJECTS): | $(ACTOR_TEXTURES_INC_C)

# Publish a bank only after its compact and full layouts have been checked together.
define extract_verified_actor_prefix
$(V)candidate=$$(mktemp "$@.tmp.XXXXXX") && \
    trap 'rm -f "$$candidate"' EXIT && \
    $(EXTRACT_DATA_FOR_MIO) "$<" "$$candidate" && \
    $(PYTHON) tools/course_actor_banks.py verify-prefix "$$candidate" "$(word 2,$^)" && \
    mv "$$candidate" "$@"
endef

define jrb_actor_bank_rules
$(JRB_ACTOR_SOURCE_DIR)/$(1)_base.o $(JRB_ACTOR_SOURCE_DIR)/$(1)_jrb_extra.o: | $(ACTOR_CI_$(1))
$(BUILD_DIR)/actors/$(1).elf $(BUILD_DIR)/actors/$(1).elf.map &: $(JRB_ACTOR_SOURCE_DIR)/$(1)_base.o \
    $(if $(filter common0,$(1)),$(ARENA_ACTOR_OBJECTS)) $(JRB_ACTOR_SOURCE_DIR)/$(1)_jrb_extra.o
	$$(call print,Linking full actor bank:,$(1),$(BUILD_DIR)/actors/$(1).elf)
	$$(V)$$(LD) -e 0 -Ttext=$$(SEGMENT_ADDRESS) -Map $(BUILD_DIR)/actors/$(1).elf.map \
	    -o $(BUILD_DIR)/actors/$(1).elf $$^

$(BUILD_DIR)/actors/jrb_$(1).elf: $(JRB_ACTOR_SOURCE_DIR)/$(1)_base.o $(if $(filter common0,$(1)),$(ARENA_SHARED_OBJECT))
	$$(call print,Linking JRB actor prefix:,$(1),$$@)
	$$(V)$$(LD) -e 0 -Ttext=$$(SEGMENT_ADDRESS) -Map $$@.map -o $$@ $$^

$(BUILD_DIR)/bin/jrb_$(1).bin: $(BUILD_DIR)/actors/jrb_$(1).elf \
    $(BUILD_DIR)/actors/$(1).bin tools/course_actor_banks.py Makefile
	$$(call print,Extracting JRB actor prefix:,$(1),$$@)
	$$(extract_verified_actor_prefix)
endef

$(foreach group,$(JRB_ACTOR_GROUPS),$(eval $(call jrb_actor_bank_rules,$(group))))

$(ARENA_ACTOR_OBJECTS): | $(ACTOR_CI_common0)

# Preserve the full bank's segmented addresses in the Bowser 3 actor window.
$(BUILD_DIR)/bin/arena_common0.bin: $(BUILD_DIR)/actors/common0.bin $(BUILD_DIR)/actors/common0.elf.map tools/jrb_actor_banks.py
	$(V)$(PYTHON) tools/jrb_actor_banks.py arena-window $< $(word 2,$^) $@

$(BUILD_DIR)/actors/jrb_group4.elf: SEGMENT_ADDRESS := 0x05000000
$(BUILD_DIR)/actors/jrb_group13.elf: SEGMENT_ADDRESS := 0x06000000
$(BUILD_DIR)/actors/jrb_common0.elf: SEGMENT_ADDRESS := 0x08000000

# Override for leveldata.elf, which otherwise matches the above pattern.
# Has to be a static pattern rule for make-4.4 and above to trigger the second
# expansion.
.SECONDEXPANSION:
$(LEVEL_ELF_FILES): $(BUILD_DIR)/levels/%/leveldata.elf: $(BUILD_DIR)/levels/%/leveldata.o $$(TEXTURE_BANK)
	$(call print,Linking ELF file:,$<,$@)
	$(V)$(LD) -e 0 -Ttext=$(SEGMENT_ADDRESS) -Map $@.map --just-symbols=$(word 2,$^) -o $@ $<
	$(V)$(if $(filter %/course_textures.elf,$^),$(PYTHON) tools/course_textures.py --nm $(CROSS)nm strip --objcopy $(OBJCOPY) $(word 2,$^) $@)

$(COURSE_TEXTURE_FILES:%=%.elf): %.elf: $(BUILD_DIR)/bin/$$(TEXTURE_GROUP).o \
    $$(@D)/script.o $$(@D)/geo.o $$(@D)/leveldata.o tools/course_textures.py
	$(call print,Packing course textures:,$(TEXTURE_GROUP),$@)
	$(V)$(PYTHON) tools/course_textures.py --nm $(CROSS)nm pack --ld $(LD) \
	    --bank $(BUILD_DIR)/bin/$(TEXTURE_GROUP).o --output $@ --overlay $(@D)/script.o \
	    --overlay $(@D)/geo.o $(filter $(@D)/%data.o,$^)

.SECONDEXPANSION:
AREA_BANK_LDFLAGS := -Ttext=0x0E000000
CASTLE_AREA_BANK_LAYOUT := levels/castle_inside/area_bank.ld
CASTLE_AREA_BANK_ELFS := $(filter $(BUILD_DIR)/levels/castle_inside/%,$(AREA_DATA:%=%.elf))
$(AREA_DATA:%=%.elf): %.elf: %.o $$(@D)/leveldata.elf $$(@D)/course_textures.elf
	$(call print,Linking area data:,$<,$@)
	$(V)$(LD) -e 0 $(AREA_BANK_LDFLAGS) -Map $@.map \
	    $(addprefix --just-symbols=,$(filter %.elf,$^)) -o $@ $<
	$(V)$(PYTHON) tools/course_textures.py --nm $(CROSS)nm strip --objcopy $(OBJCOPY) $(word 2,$(filter %.elf,$^)) $@

$(CASTLE_AREA_BANK_ELFS): private AREA_BANK_LDFLAGS := -T $(CASTLE_AREA_BANK_LAYOUT)
$(CASTLE_AREA_BANK_ELFS): $(CASTLE_AREA_BANK_LAYOUT) Makefile

$(BUILD_DIR)/%.bin: $(BUILD_DIR)/%.elf
	$(call print,Extracting compressible data from:,$<,$@)
	$(V)$(EXTRACT_DATA_FOR_MIO) $< $@

$(BUILD_DIR)/levels/castle_inside/area%_data.bin: $(BUILD_DIR)/levels/castle_inside/area%_data.elf Makefile
	$(call print,Extracting Castle area bank from:,$<,$@)
	$(V)$(OBJCOPY) -O binary --only-section=.castle_area_bank_header --only-section=.data $< $@

$(BUILD_DIR)/levels/%/leveldata.bin: $(BUILD_DIR)/levels/%/leveldata.elf
	$(call print,Extracting compressible data from:,$<,$@)
	$(V)$(EXTRACT_DATA_FOR_MIO) $< $@

include make/lz4t.mk

#==============================================================================#
# Sound File Generation                                                        #
#==============================================================================#

$(BUILD_DIR)/%.table: %.aiff $(AIFF_EXTRACT_CODEBOOK)
	$(call print,Extracting codebook:,$<,$@)
	$(V)$(AIFF_EXTRACT_CODEBOOK) $< $@

$(BUILD_DIR)/%.aifc: $(BUILD_DIR)/%.table %.aiff $(VADPCM_ENC)
	$(call print,Encoding ADPCM:,$(word 2,$^),$@)
	$(V)$(VADPCM_ENC) -c $< $(word 2,$^) $@

$(SOUND_BIN_DIR)/sound_data.ctl $(SOUND_BIN_DIR)/sound_data.tbl &: \
    tools/assemble_sound.py sound/sound_banks/ $(SOUND_BANK_FILES) $(SOUND_SAMPLE_AIFCS)
	$(call print,Generating sound banks:,$<,$@)
	$(V)$(PYTHON) $< $(BUILD_DIR)/sound/samples/ sound/sound_banks/ \
	    $(SOUND_BIN_DIR)/sound_data.ctl $(SOUND_BIN_DIR)/ctl_header \
	    $(SOUND_BIN_DIR)/sound_data.tbl $(SOUND_BIN_DIR)/tbl_header $(C_DEFINES)

$(SOUND_BIN_DIR)/sequences.bin $(SOUND_BIN_DIR)/bank_sets &: \
    tools/assemble_sound.py $(SOUND_BANK_FILES) sound/sequences.json $(SOUND_SEQUENCE_DIRS) $(SOUND_SEQUENCE_FILES)
	$(call print,Generating sequences:,$<,$@)
	$(V)$(PYTHON) $< --sequences $(SOUND_BIN_DIR)/sequences.bin $(SOUND_BIN_DIR)/sequences_header \
	    $(SOUND_BIN_DIR)/bank_sets sound/sound_banks/ sound/sequences.json $(SOUND_SEQUENCE_FILES) $(C_DEFINES)

$(SOUND_BIN_DIR)/%.m64: $(SOUND_BIN_DIR)/%.o
	$(call print,Converting to M64:,$<,$@)
	$(V)$(OBJCOPY) -j .rodata $< -O binary $@


#==============================================================================#
# Generated Source Code Files                                                  #
#==============================================================================#

# Convert binary file to a comma-separated list of byte values for inclusion in C code
$(BUILD_DIR)/%.inc.c: $(BUILD_DIR)/%
	$(call print,Converting to C:,$<,$@)
	$(V)hexdump -v -e '1/1 "0x%X,"' $< > $@
	$(V)echo >> $@

# Generate animation data
$(BUILD_DIR)/assets/mario_anim_data.c: $(wildcard assets/anims/*.inc.c) tools/mario_anims_converter.py tools/source_asset.py assets/rom/arrays.json.gz
	@$(PRINT) "$(GREEN)Generating animation data $(NO_COL)\n"
	$(V)$(PYTHON) $(TOOLS_DIR)/mario_anims_converter.py > $@

# Generate demo input data
$(BUILD_DIR)/assets/demo_data.c: assets/demo_data.json $(wildcard assets/demos/*.bin)
	@$(PRINT) "$(GREEN)Generating demo data $(NO_COL)\n"
	$(V)$(PYTHON) $(TOOLS_DIR)/demo_data_converter.py assets/demo_data.json $(DEF_INC_CFLAGS) > $@

# Encode in-game text strings
$(BUILD_DIR)/include/text_strings.h: include/text_strings.h.in text/charmap.txt $(TEXTCONV)
	$(call print,Encoding:,$<,$@)
	$(V)$(TEXTCONV) text/charmap.txt $< $@
$(BUILD_DIR)/text/encoded_text.inc.c: text/define_text.inc.c text/define_courses.inc.c text/courses.h text/charmap.txt $(TEXTCONV)
$(BUILD_DIR)/text/encoded_dialogs.inc.c: text/define_dialogs.inc.c \
  include/dialog_ids.h text/dialogs.h text/simpleflips_dialogs.h text/castle_lobby_finale_dialogs.h \
  include/simpleflips_messages.inc.h text/charmap.txt $(TEXTCONV)
$(BUILD_DIR)/text/encoded_text.inc.c $(BUILD_DIR)/text/encoded_dialogs.inc.c:
	$(call print,Encoding:,$<,$@)
	$(V)preprocessed=$$(mktemp "$@.tmp.XXXXXX") && \
	    trap 'rm -f "$$preprocessed"' EXIT && \
	    $(CPP) $(CPPFLAGS) $< -o "$$preprocessed" && \
	    $(TEXTCONV) text/charmap.txt "$$preprocessed" $@

# Level headers
$(BUILD_DIR)/include/level_headers.h: levels/level_headers.h.in levels/level_defines.h
	$(call print,Preprocessing level headers:,$<,$@)
	$(V)$(CPP) $(CPPFLAGS) -I . $< | sed -E 's|(.+)|#include "\1"|' > $@

# Generate version_data.h
$(BUILD_DIR)/src/game/version_data.h: tools/make_version.sh
	@$(PRINT) "$(GREEN)Generating:  $(BLUE)$@ $(NO_COL)\n"
	$(V)sh tools/make_version.sh $(CROSS) > $@

#==============================================================================#
# Compilation Recipes                                                          #
#==============================================================================#

# Compile C code
ifeq ($(QUALITY_CONFIG_ONLY)$(DRY_RUN),)
ifeq ($(FIXLIGHTS),1)
# This must not be run multiple times at once, so we run it ahead of time rather than in a rule
DUMMY != $(PYTHON) $(FIXLIGHTS_PY) actors
ifneq ($(.SHELLSTATUS),0)
  $(error Failed to convert actor lighting)
endif
DUMMY != $(PYTHON) $(FIXLIGHTS_PY) levels
ifneq ($(.SHELLSTATUS),0)
  $(error Failed to convert level lighting)
endif
endif
endif
$(BUILD_DIR)/%.o: %.c
	$(call print,Compiling:,$<,$@)
	$(V)$(CC) -c $(CFLAGS) -MMD -MP -MF $(BUILD_DIR)/$*.d  -o $@ $<
$(BUILD_DIR)/%.o: %.cpp
	$(call print,Compiling (C++):,$<,$@)
	$(V)$(CXX) -c $(CFLAGS) -std=c++17 -Wno-register -MMD -MP -MF $(BUILD_DIR)/$*.d  -o $@ $<
$(BUILD_DIR)/%.o: $(BUILD_DIR)/%.c
	$(call print,Compiling:,$<,$@)
	$(V)$(CC) -c $(CFLAGS) -MMD -MP -MF $(BUILD_DIR)/$*.d  -o $@ $<

# Assemble assembly code
$(BUILD_DIR)/%.o: %.s
	$(call print,Assembling:,$<,$@)
	$(V)$(CROSS)gcc -c $(ASMFLAGS) $(foreach i,$(INCLUDE_DIRS),-Wa,-I$(i)) -x assembler-with-cpp -MMD -MP -MF $(BUILD_DIR)/$*.d  -o $@ $<

# Assemble RSP assembly code
$(BUILD_DIR)/rsp/%.bin $(BUILD_DIR)/rsp/%_data.bin: asm/rsp_%.asm asm/rsp_defs.inc
	$(call print,Assembling:,$<,$@)
	$(V)$(RSPASM) -sym $@.sym $(RSPASMFLAGS) -strequ CODE_FILE $(BUILD_DIR)/rsp/$*.bin -strequ DATA_FILE $(BUILD_DIR)/rsp/$*_data.bin $<

# Run linker script through the C preprocessor
$(BUILD_DIR)/$(LD_SCRIPT): $(LD_SCRIPT) $(BUILD_DIR)/goddard.txt
	$(call print,Preprocessing linker script:,$<,$@)
	$(V)$(CPP) $(CPPFLAGS) -DENGINE_LTO=$(ENGINE_LTO) -DJRB_PERF_LINK_LAYOUT=$(JRB_PERF_LINK_LAYOUT) -DBUILD_DIR=$(BUILD_DIR) -DULTRALIB=lib$(ULTRALIB) -MMD -MP -MT $@ -MF $@.d -o $@ $<

# Recreate the archive on layout changes. Updating it in place preserves
# the previous member order, even when the input list has been sorted.
$(BUILD_DIR)/libgoddard.a: $(GODDARD_O_FILES) Makefile
	@$(PRINT) "$(GREEN)Linking libgoddard:  $(BLUE)$@ $(NO_COL)\n"
	$(V)$(RM) $@.tmp
	$(V)$(AR) rcs -o $@.tmp $(GODDARD_O_FILES) && mv $@.tmp $@

# SS2: Goddard rules to get size
$(BUILD_DIR)/make/sm64_prelim.ld: $(LD_SCRIPT) $(LINK_O_FILES) $(YAY0_OBJ_FILES) $(SEG_FILES) $(BUILD_DIR)/libgoddard.a
	$(call print,Preprocessing preliminary linker script:,$<,$@)
	$(V)$(CPP) $(CPPFLAGS) -DENGINE_LTO=$(ENGINE_LTO) -DJRB_PERF_LINK_LAYOUT=$(JRB_PERF_LINK_LAYOUT) -DPRELIMINARY=1 -DBUILD_DIR=$(BUILD_DIR) -DULTRALIB=lib$(ULTRALIB) -MMD -MP -MT $@ -MF $@.d -o $@ $<

$(BUILD_DIR)/sm64_prelim.elf $(BUILD_DIR)/sm64_prelim.map &: $(BUILD_DIR)/make/sm64_prelim.ld
	$(call print,Linking preliminary ELF:,$<,$(BUILD_DIR)/sm64_prelim.elf)
	$(V)$(LD) --gc-sections $(ENGINE_G16_LDFLAGS) -L $(BUILD_DIR) -T $< -Map $(BUILD_DIR)/sm64_prelim.map --no-check-sections $(addprefix -R ,$(SEG_FILES)) -o $(BUILD_DIR)/sm64_prelim.elf $(LINK_O_FILES) $(GCC_PROFILE_LIB) -L$(LIBS_DIR) -l$(ULTRALIB) -Llib $(LINK_LIBRARIES) -u sprintf -u osMapTLB -Llib/gcclib/$(LIBGCCDIR) -lgcc

$(BUILD_DIR)/goddard.txt: $(BUILD_DIR)/sm64_prelim.map tools/getGoddardSize.py
	$(call print,Getting Goddard size...)
	$(V)python3 tools/getGoddardSize.py $(BUILD_DIR)/sm64_prelim.map $(BUILD_DIR)

$(SYMBOL_TABLE): $(BUILD_DIR)/sm64_prelim.elf $(TOOLS_DIR)/n64sym
	$(call print,Generating symbol table:,$(@F))
	$(V)tools/n64sym $(DEBUG_EXPORT_ALL_LINES_FLAG) --objdump $(OBJDUMP) --addr2line $(ADDR2LINE) $(BUILD_DIR)/sm64_prelim.elf
	$(call print,Assembling:,$@)
	$(LD) -r -b binary -o $@ $(BUILD_DIR)/sm64_prelim.sym

# Link SM64 ELF file
$(ELF): $(BUILD_DIR)/sm64_prelim.elf $(SYMBOL_TABLE) $(LINK_O_FILES) $(YAY0_OBJ_FILES) $(SEG_FILES) $(BUILD_DIR)/$(LD_SCRIPT) $(BUILD_DIR)/libgoddard.a
	@$(PRINT) "$(GREEN)Linking ELF file:  $(BLUE)$@ $(NO_COL)\n"
	$(V)$(LD) --gc-sections $(ENGINE_G16_LDFLAGS) -L $(BUILD_DIR) -T $(BUILD_DIR)/$(LD_SCRIPT) -T goddard.txt -Map $(BUILD_DIR)/sm64.$(VERSION).map --no-check-sections $(addprefix -R ,$(SEG_FILES)) -o $@ $(LINK_O_FILES) $(GCC_PROFILE_LIB) -L$(LIBS_DIR) -l$(ULTRALIB) -Llib $(LINK_LIBRARIES) -u sprintf -u osMapTLB -Llib/gcclib/$(LIBGCCDIR) -lgcc

# Build ROM
$(ROM): $(ELF) $(N64CKSUM) $(TOOLS_DIR)/stamp_rom_build_id.py
	$(call print,Building ROM:,$<,$@)
	$(V)tmpdir=$$(mktemp -d "$@.tmp.XXXXXX") && \
	    candidate="$$tmpdir/$(@F)" && \
	    trap 'rm -f "$$candidate"; rmdir "$$tmpdir"' EXIT && \
	    $(OBJCOPY) --pad-to=0x101000 --gap-fill=0xFF $< "$$candidate" -O binary && \
	    $(N64CKSUM) "$$candidate" && \
	    $(PYTHON) $(TOOLS_DIR)/stamp_rom_build_id.py "$$candidate" && \
	    mv "$$candidate" "$@"

$(BUILD_DIR)/$(TARGET).objdump: $(ELF)
	$(OBJDUMP) -D $< > $@

.PHONY: all clean distclean default test load unf rebuildtools
.DELETE_ON_ERROR:
# with no prerequisites, .SECONDARY causes no intermediate target to be removed
.SECONDARY:

# Remove built-in rules, to improve performance
MAKEFLAGS += --no-builtin-rules

-include $(DEP_FILES)

# Read-only launcher metadata: use the same resolved options as the actual build.
.PHONY: print-build-paths
print-build-paths: ; $(info BUILD_ROM=$(ROM)) $(info BUILD_ELF=$(ELF)) $(info BUILD_AUDIO_TRIAL=$(AUDIO_TRIAL)) $(info BUILD_AUDIO_QUALITY_TRIAL=$(AUDIO_QUALITY_TRIAL)) $(info BUILD_AUDIO_LINEAR_ENVELOPES=$(AUDIO_LINEAR_ENVELOPES)) $(info BUILD_AUDIO_LOW_LATENCY=$(AUDIO_LOW_LATENCY)) $(info BUILD_GRUCODE=$(GRUCODE)) $(info BUILD_SAVETYPE=$(SAVETYPE)) $(info BUILD_FIRE_SPITTER_SLEEP_TRIAL=$(FIRE_SPITTER_SLEEP_TRIAL)) $(info BUILD_SKEETER_WATER_SLEEP_TRIAL=$(SKEETER_WATER_SLEEP_TRIAL)) $(info BUILD_ENEMY_PATROL_SLEEP_TRIAL=$(ENEMY_PATROL_SLEEP_TRIAL)) $(info BUILD_ENGINE_LTO=$(ENGINE_LTO)) $(info BUILD_ENGINE_G16=$(ENGINE_G16)) $(info BUILD_GCC_PROFILE=$(GCC_PROFILE)) $(info BUILD_JRB_PERF_TRIALS=$(JRB_PERF_TRIALS)) $(info BUILD_JRB_PERF_LINK_LAYOUT=$(JRB_PERF_LINK_LAYOUT)) $(info BUILD_RENDERER_PROFILE=$(RENDERER_PROFILE)) $(info BUILD_MATH_PROFILE=$(MATH_PROFILE)) $(info BUILD_RESIDENT_ZERO_BSS=$(RESIDENT_ZERO_BSS)) @true

print-% : ; $(info $* is a $(flavor $*) variable set to [$($*)]) @true

.PHONY: quality-flags
quality-flags: ; $(info QUALITY_CFLAGS=$(CFLAGS)) $(info QUALITY_C_FILES=$(C_FILES) $(GODDARD_C_FILES) $(call sorted-wildcard,levels/*/area*_data.c)) $(info QUALITY_BUILD_DIR=$(BUILD_DIR)) @true

# .incbin inputs are not discovered by the C preprocessor dependency scanner.
$(BUILD_DIR)/lib/gspF3DZEX2.NoN_PosLight.fifo.o: \
    lib/PR/f3dzex/fifo/F3DZEX_NoN.bin lib/PR/f3dzex/fifo/F3DZEX_NoN_data.bin
