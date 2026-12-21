# --------------------------------------
# General Rules
# --------------------------------------

# obtain a list of segments from the *.c files in bin directory
SEGMENTS := \
    $(notdir $(basename $(call sorted-wildcard,bin/*.c))) \
    $(addsuffix _skybox,$(notdir $(basename $(call sorted-wildcard,textures/skyboxes/*.png))))

COURSE_TEXTURE_GROUPS := cave fire generic grass inside machine mountain outside sky snow spooky water
ROM_BIN_SEGMENTS := $(filter-out $(COURSE_TEXTURE_GROUPS),$(SEGMENTS))
COURSE_TEXTURE_LEVELS := $(shell sed -n 's/^DEFINE_COURSE_TEXTURES(\([a-z0-9_]*\))$$/\1/p' levels/course_texture_banks.h)
COURSE_TEXTURE_FILES := $(COURSE_TEXTURE_LEVELS:%=$(BUILD_DIR)/levels/%/course_textures)
JRB_ACTOR_GROUPS := group4 group13 common0
JRB_ACTOR_BANKS := $(JRB_ACTOR_GROUPS:%=$(BUILD_DIR)/bin/jrb_%)
JRB_ACTOR_SOURCE_DIR := $(BUILD_DIR)/actors/jrb_banks
JRB_ACTOR_SOURCE_FILES := $(foreach group,$(JRB_ACTOR_GROUPS),$(JRB_ACTOR_SOURCE_DIR)/$(group)_base.c $(JRB_ACTOR_SOURCE_DIR)/$(group)_jrb_extra.c)
ARENA_SHARED_OBJECT := $(JRB_ACTOR_SOURCE_DIR)/common0_arena_shared.o
ARENA_ACTOR_OBJECTS := $(ARENA_SHARED_OBJECT) $(JRB_ACTOR_SOURCE_DIR)/common0_arena_amp.o
JRB_ACTOR_SOURCE_FILES += $(ARENA_ACTOR_OBJECTS:.o=.c)
JRB_ACTOR_BASE_OBJECTS := $(JRB_ACTOR_GROUPS:%=$(JRB_ACTOR_SOURCE_DIR)/%_base.o)
JRB_ACTOR_EXTRA_OBJECTS := $(JRB_ACTOR_GROUPS:%=$(JRB_ACTOR_SOURCE_DIR)/%_jrb_extra.o)
JRB_ACTOR_OBJECTS := $(JRB_ACTOR_BASE_OBJECTS) $(JRB_ACTOR_EXTRA_OBJECTS) $(ARENA_ACTOR_OBJECTS)

# Directories containing PNG files
TEXTURE_DIRS := \
    $(wildcard textures/*/) \
    $(filter %/,$(wildcard actors/*/))

# NOTE: textures assume naming convention "texture.<encoding>.png" generates "texture.<encoding>"

ACTOR_GROUPS := \
    group0  \
    group1  \
    group2  \
    group3  \
    group4  \
    group5  \
    group6  \
    group7  \
    group8  \
    group9  \
    group10 \
    group11 \
    group12 \
    group13 \
    group14 \
    group15 \
    group16 \
    group17 \
    common0 \
    common1

LEVEL_FILES := $(addsuffix leveldata,$(LEVEL_DIRS))

LEVEL_ELF_FILES := $(foreach level_dir,$(LEVEL_DIRS),$(BUILD_DIR)/levels/$(level_dir)leveldata.elf)
AREA_DATA := $(addprefix $(BUILD_DIR)/,$(basename $(call sorted-wildcard,levels/*/area[1-7]_data.c)))

SEG_FILES := \
    $(BUILD_DIR)/levels/ending/bunny.elf \
    $(ROM_BIN_SEGMENTS:%=$(BUILD_DIR)/bin/%.elf) \
    $(ACTOR_GROUPS:%=$(BUILD_DIR)/actors/%.elf) \
    $(LEVEL_FILES:%=$(BUILD_DIR)/levels/%.elf) \
    $(AREA_DATA:%=%.elf)

YAY0_FILES = \
    $(BUILD_DIR)/levels/ending/bunny.szp \
    $(ROM_BIN_SEGMENTS:%=$(BUILD_DIR)/bin/%.szp) \
    $(ACTOR_GROUPS:%=$(BUILD_DIR)/actors/%.szp) \
    $(LEVEL_FILES:%=$(BUILD_DIR)/levels/%.szp) \
    $(AREA_DATA:%=%.szp) \
    $(COURSE_TEXTURE_FILES:%=%.szp) \
    $(JRB_ACTOR_BANKS:%=%.szp) $(BUILD_DIR)/bin/arena_common0.szp

YAY0_OBJ_FILES = $(YAY0_FILES:.szp=.szp.o)


# --------------------------------------
# Actor Rules
# --------------------------------------

ACTOR_TEXTURES := $(wildcard actors/*/*.png)
ACTOR_TEXTURES_INC_C := $(ACTOR_TEXTURES:%.png=$(BUILD_DIR)/%.inc.c)

# Actor dependencies
$(BUILD_DIR)/actors/group0.o:  | $(ACTOR_TEXTURES_INC_C)
$(BUILD_DIR)/actors/group1.o:  | $(ACTOR_TEXTURES_INC_C)
$(BUILD_DIR)/actors/group2.o:  | $(ACTOR_TEXTURES_INC_C)
$(BUILD_DIR)/actors/group3.o:  | $(ACTOR_TEXTURES_INC_C)
$(BUILD_DIR)/actors/group4.o:  | $(ACTOR_TEXTURES_INC_C)
$(BUILD_DIR)/actors/group5.o:  | $(ACTOR_TEXTURES_INC_C)
$(BUILD_DIR)/actors/group6.o:  | $(ACTOR_TEXTURES_INC_C)
$(BUILD_DIR)/actors/group7.o:  | $(ACTOR_TEXTURES_INC_C)
$(BUILD_DIR)/actors/group8.o:  | $(ACTOR_TEXTURES_INC_C)
$(BUILD_DIR)/actors/group9.o:  | $(ACTOR_TEXTURES_INC_C)
$(BUILD_DIR)/actors/group10.o: | $(ACTOR_TEXTURES_INC_C)
$(BUILD_DIR)/actors/group11.o: | $(ACTOR_TEXTURES_INC_C)
$(BUILD_DIR)/actors/group12.o: | $(ACTOR_TEXTURES_INC_C)
$(BUILD_DIR)/actors/group13.o: | $(ACTOR_TEXTURES_INC_C)
$(BUILD_DIR)/actors/group14.o: | $(ACTOR_TEXTURES_INC_C)
$(BUILD_DIR)/actors/group15.o: | $(ACTOR_TEXTURES_INC_C)
$(BUILD_DIR)/actors/group16.o: | $(ACTOR_TEXTURES_INC_C)
$(BUILD_DIR)/actors/group17.o: | $(ACTOR_TEXTURES_INC_C)
$(BUILD_DIR)/actors/common0.o: | $(ACTOR_TEXTURES_INC_C)
$(BUILD_DIR)/actors/common1.o: | $(ACTOR_TEXTURES_INC_C)

# Actor Elf Files
$(BUILD_DIR)/actors/group0.elf:  SEGMENT_ADDRESS := 0x04000000
$(BUILD_DIR)/actors/group1.elf:  SEGMENT_ADDRESS := 0x05000000
$(BUILD_DIR)/actors/group2.elf:  SEGMENT_ADDRESS := 0x05000000
$(BUILD_DIR)/actors/group3.elf:  SEGMENT_ADDRESS := 0x05000000
$(BUILD_DIR)/actors/group4.elf $(BUILD_DIR)/actors/group4.elf.map: SEGMENT_ADDRESS := 0x05000000
$(BUILD_DIR)/actors/group5.elf:  SEGMENT_ADDRESS := 0x05000000
$(BUILD_DIR)/actors/group6.elf:  SEGMENT_ADDRESS := 0x05000000
$(BUILD_DIR)/actors/group7.elf:  SEGMENT_ADDRESS := 0x05000000
$(BUILD_DIR)/actors/group8.elf:  SEGMENT_ADDRESS := 0x05000000
$(BUILD_DIR)/actors/group9.elf:  SEGMENT_ADDRESS := 0x05000000
$(BUILD_DIR)/actors/group10.elf: SEGMENT_ADDRESS := 0x05000000
$(BUILD_DIR)/actors/group11.elf: SEGMENT_ADDRESS := 0x05000000
$(BUILD_DIR)/actors/group12.elf: SEGMENT_ADDRESS := 0x06000000
$(BUILD_DIR)/actors/group13.elf $(BUILD_DIR)/actors/group13.elf.map: SEGMENT_ADDRESS := 0x06000000
$(BUILD_DIR)/actors/group14.elf: SEGMENT_ADDRESS := 0x06000000
$(BUILD_DIR)/actors/group15.elf: SEGMENT_ADDRESS := 0x06000000
$(BUILD_DIR)/actors/group16.elf: SEGMENT_ADDRESS := 0x06000000
$(BUILD_DIR)/actors/group17.elf: SEGMENT_ADDRESS := 0x06000000
$(BUILD_DIR)/actors/common0.elf $(BUILD_DIR)/actors/common0.elf.map: SEGMENT_ADDRESS := 0x08000000
$(BUILD_DIR)/actors/common1.elf: SEGMENT_ADDRESS := 0x03000000

# --------------------------------------
# Level Rules
# --------------------------------------

$(BUILD_DIR)/levels/%/leveldata.elf: SEGMENT_ADDRESS := 0x07000000

# HACKERSM64_DO: Generate these rules from the level configs?

define level_rules =
    $(1)_SEG7_FILES     := $$(patsubst %.png,%.inc.c,$(if $(filter ending,$(1)),levels/ending/cake.png,$$(wildcard levels/$(1)/*.png)))
    $$(BUILD_DIR)/levels/$(1)/leveldata.o: $$(addprefix $$(BUILD_DIR)/,$$($(1)_SEG7_FILES))
    $$(filter $$(BUILD_DIR)/levels/$(1)/%,$$(AREA_DATA:%=%.o)): $$(addprefix $$(BUILD_DIR)/,$$($(1)_SEG7_FILES))
    $$(BUILD_DIR)/levels/$(1)/leveldata.elf: TEXTURE_BANK := $$(if $$(filter $(1),$$(COURSE_TEXTURE_LEVELS)),$$(BUILD_DIR)/levels/$(1)/course_textures.elf,$$(BUILD_DIR)/bin/$(2).elf)
    $$(BUILD_DIR)/levels/$(1)/course_textures.elf: TEXTURE_GROUP := $(2)
    $$(BUILD_DIR)/levels/$(1)/course_textures.elf: $$(filter $$(BUILD_DIR)/levels/$(1)/%,$$(AREA_DATA:%=%.o))
endef

ifeq ($(QUALITY_CONFIG_ONLY),)
ifneq ($(MAKECMDGOALS),clean)
ifneq ($(MAKECMDGOALS),distclean)
ifeq ($(DRY_RUN),)
$(BUILD_DIR)/level_rules.mk: levels/level_rules.mk levels/level_defines.h levels/course_texture_banks.h
	$(call print,Preprocessing level make rules:,$<,$@)
	$(V)$(CPP) $(CPPFLAGS) $(VERSION_CFLAGS) -I . -o $@ $<
include $(BUILD_DIR)/level_rules.mk
endif
endif
endif
endif

# --------------------------------------
# Extra Level Rules
# --------------------------------------
$(eval $(call level_rules,intro,generic)) # Intro (Super Mario 64 Logo)
$(eval $(call level_rules,menu,generic)) # Menu (File Select)

# --------------------------------------
# Cake Texture Rules
# --------------------------------------

# The finale occupies segment 7 in place of the normal cake.
$(BUILD_DIR)/levels/ending/bunny.o: levels/ending/bunny.c $(BUILD_DIR)/levels/ending/bunny.rgba32.inc.c
	$(call print,Compiling finale artwork:,$<,$@)
	$(V)$(CC) -c $(CFLAGS) -MMD -MP -MF $(@:.o=.d) -o $@ $<

$(BUILD_DIR)/levels/ending/bunny.elf: SEGMENT_ADDRESS := 0x07000000

# Ending cake textures are generated in a special way
$(BUILD_DIR)/levels/ending/cake.inc.c: levels/ending/cake.png $(TOOLS_DIR)/skyconv
	$(call print,Splitting:,$<,$@)
	$(V)$(SKYCONV) --type cake --split $< $(BUILD_DIR)/levels/ending

# --------------------------------------
# Texture Bin Rules
# --------------------------------------

# Others
SEGMENT2_TEXTURES               := $(wildcard $(TEXTURE_DIR)/segment2/*.png)
TITLE_SCREEN_BG_TEXTURES        := $(wildcard $(TEXTURE_DIR)/title_screen_bg/*.png)
TITLE_SCREEN_BG_TEXTURES        += $(TEXTURE_DIR)/custom/rumble_pak_supported.rgba16.png
SPOOKY_TEXTURES                 := $(wildcard $(TEXTURE_DIR)/spooky/*.png)
GENERIC_TEXTURES                := $(wildcard $(TEXTURE_DIR)/generic/*.png)
OUTSIDE_TEXTURES                := $(wildcard $(TEXTURE_DIR)/outside/*.png)
SNOW_TEXTURES                   := $(wildcard $(TEXTURE_DIR)/snow/*.png)
EFFECT_TEXTURES                 := $(wildcard $(TEXTURE_DIR)/effect/*.png)
CAVE_TEXTURES                   := $(wildcard $(TEXTURE_DIR)/cave/*.png)
INSIDE_TEXTURES                 := $(wildcard $(TEXTURE_DIR)/inside/*.png)
WATER_TEXTURES                  := $(wildcard $(TEXTURE_DIR)/water/*.png)
FIRE_TEXTURES_TEXTURES          := $(wildcard $(TEXTURE_DIR)/fire/*.png)
SKY_TEXTURES                    := $(wildcard $(TEXTURE_DIR)/sky/*.png)
MACHINE_TEXTURES                := $(wildcard $(TEXTURE_DIR)/machine/*.png)
MOUNTAIN_TEXTURES               := $(wildcard $(TEXTURE_DIR)/mountain/*.png)
GRASS_TEXTURES                  := $(wildcard $(TEXTURE_DIR)/grass/*.png)

# Texture Files
$(COURSE_TEXTURE_GROUPS:%=$(BUILD_DIR)/bin/%.o): private CFLAGS += -fdata-sections
$(COURSE_TEXTURE_GROUPS:%=$(BUILD_DIR)/bin/%.o): make/segments.mk
$(BUILD_DIR)/bin/segment2.o:        $(SEGMENT2_TEXTURES:%.png=$(BUILD_DIR)/%.inc.c)
$(BUILD_DIR)/bin/title_screen_bg.o: $(TITLE_SCREEN_BG_TEXTURES:%.png=$(BUILD_DIR)/%.inc.c)
$(BUILD_DIR)/bin/spooky.o:          $(SPOOKY_TEXTURES:%.png=$(BUILD_DIR)/%.inc.c)
$(BUILD_DIR)/bin/generic.o:         $(GENERIC_TEXTURES:%.png=$(BUILD_DIR)/%.inc.c)
$(BUILD_DIR)/bin/outside.o:         $(OUTSIDE_TEXTURES:%.png=$(BUILD_DIR)/%.inc.c)
$(BUILD_DIR)/bin/snow.o:            $(SNOW_TEXTURES:%.png=$(BUILD_DIR)/%.inc.c)
$(BUILD_DIR)/bin/effect.o:          $(EFFECT_TEXTURES:%.png=$(BUILD_DIR)/%.inc.c)
$(BUILD_DIR)/bin/cave.o:            $(CAVE_TEXTURES:%.png=$(BUILD_DIR)/%.inc.c)
$(BUILD_DIR)/bin/inside.o:          $(INSIDE_TEXTURES:%.png=$(BUILD_DIR)/%.inc.c)
# Supply the generated painting images on the first build, before compiler depfiles exist.
$(BUILD_DIR)/bin/inside.o: | $(patsubst %.png,$(BUILD_DIR)/%.inc.c,$(wildcard levels/castle_inside/*.rgba16.png))
# The finale and the SimpleFlips room include textures from outside their course folders.
$(BUILD_DIR)/levels/castle_inside/area4_data.o $(BUILD_DIR)/levels/jrb/area3_data.o: | $(ACTOR_TEXTURES_INC_C)
$(BUILD_DIR)/levels/castle_inside/area4_data.o: | \
    $(BUILD_DIR)/textures/inside/inside_castle_textures.04000.rgba16.inc.c \
    $(BUILD_DIR)/textures/water/jrb_textures.02800.rgba16.inc.c
$(BUILD_DIR)/bin/water.o:           $(WATER_TEXTURES:%.png=$(BUILD_DIR)/%.inc.c)
$(BUILD_DIR)/bin/fire.o:            $(FIRE_TEXTURES_TEXTURES:%.png=$(BUILD_DIR)/%.inc.c)
$(BUILD_DIR)/bin/sky.o:             $(SKY_TEXTURES:%.png=$(BUILD_DIR)/%.inc.c)
$(BUILD_DIR)/bin/machine.o:         $(MACHINE_TEXTURES:%.png=$(BUILD_DIR)/%.inc.c)
$(BUILD_DIR)/bin/mountain.o:        $(MOUNTAIN_TEXTURES:%.png=$(BUILD_DIR)/%.inc.c)
$(BUILD_DIR)/bin/grass.o:           $(GRASS_TEXTURES:%.png=$(BUILD_DIR)/%.inc.c)

# Others
$(BUILD_DIR)/bin/segment2.elf:           SEGMENT_ADDRESS := 0x02000000
$(BUILD_DIR)/bin/title_screen_bg.elf:    SEGMENT_ADDRESS := 0x0A000000
$(BUILD_DIR)/bin/debug_level_select.elf: SEGMENT_ADDRESS := 0x07000000
$(BUILD_DIR)/bin/effect.elf:             SEGMENT_ADDRESS := 0x0B000000
$(BUILD_DIR)/bin/spooky.elf:             SEGMENT_ADDRESS := 0x09000000
$(BUILD_DIR)/bin/generic.elf:            SEGMENT_ADDRESS := 0x09000000
$(BUILD_DIR)/bin/outside.elf:            SEGMENT_ADDRESS := 0x09000000
$(BUILD_DIR)/bin/snow.elf:               SEGMENT_ADDRESS := 0x09000000
$(BUILD_DIR)/bin/cave.elf:               SEGMENT_ADDRESS := 0x09000000
$(BUILD_DIR)/bin/inside.elf:             SEGMENT_ADDRESS := 0x09000000
$(BUILD_DIR)/bin/water.elf:              SEGMENT_ADDRESS := 0x09000000
$(BUILD_DIR)/bin/fire.elf:               SEGMENT_ADDRESS := 0x09000000
$(BUILD_DIR)/bin/sky.elf:                SEGMENT_ADDRESS := 0x09000000
$(BUILD_DIR)/bin/machine.elf:            SEGMENT_ADDRESS := 0x09000000
$(BUILD_DIR)/bin/mountain.elf:           SEGMENT_ADDRESS := 0x09000000
$(BUILD_DIR)/bin/grass.elf:              SEGMENT_ADDRESS := 0x09000000
# --------------------------------------
# Skybox Rules
# --------------------------------------

$(BUILD_DIR)/bin/%_skybox.c: textures/skyboxes/%.png $(TOOLS_DIR)/skyconv
	$(call print,Splitting:,$<,$@)
	$(V)$(SKYCONV) --type sky --split $< $(BUILD_DIR)/bin

$(BUILD_DIR)/bin/%_skybox.elf: SEGMENT_ADDRESS := 0x0A000000

# --------------------------------------
# Misc Rules
# --------------------------------------

# intro and ipl3 textures are not compressed
INTRO_RAW_FILES              := $(wildcard $(TEXTURE_DIR)/intro_raw/*.png)
$(BUILD_DIR)/src/goddard/renderer.o: $(addprefix $(BUILD_DIR)/,$(patsubst %.png,%.inc.c,$(INTRO_RAW_FILES)))

IPL3_TEXTURE_FILES          := $(wildcard $(TEXTURE_DIR)/ipl3_raw/*.png)
IPL3_RAW_FILES              := $(addprefix $(BUILD_DIR)/,$(patsubst %.png,%,$(IPL3_TEXTURE_FILES)))

CRASH_TEXTURE_FILES         := $(wildcard $(TEXTURE_DIR)/crash_custom/*.png)
CRASH_TEXTURE_C_FILES       := $(addprefix $(BUILD_DIR)/,$(patsubst %.png,%.inc.c,$(CRASH_TEXTURE_FILES)))

FASTTEXT_TEXTURE_FILES      := $(wildcard $(TEXTURE_DIR)/fasttext/*.png)
FASTTEXT_TEXTURE_C_FILES    := $(addprefix $(BUILD_DIR)/,$(patsubst %.png,%.inc.c,$(FASTTEXT_TEXTURE_FILES)))
