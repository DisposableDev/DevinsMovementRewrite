# Course-only actor prefixes. The matching full group links retained assets
# first and appends the omitted actors after them, keeping the course bank a
# byte-identical prefix for the shared geo layouts.
COURSE_ACTOR_BANKS := hmc_group6 bbh_group17 grounds_group10 grounds_group15
COURSE_ACTOR_SOURCE_DIR := $(BUILD_DIR)/actors/course_actor_banks
COURSE_ACTOR_SOURCE_FILES := $(foreach bank,$(COURSE_ACTOR_BANKS),\
    $(COURSE_ACTOR_SOURCE_DIR)/$(bank)_base.c $(COURSE_ACTOR_SOURCE_DIR)/$(bank)_extra.c)
COURSE_ACTOR_OBJECTS := $(COURSE_ACTOR_SOURCE_FILES:.c=.o)

DEP_FILES += $(COURSE_ACTOR_OBJECTS:.o=.d)
DEP_TRACKED_OBJECTS += $(COURSE_ACTOR_OBJECTS)
YAY0_FILES += $(COURSE_ACTOR_BANKS:%=$(BUILD_DIR)/bin/%.szp)

$(COURSE_ACTOR_SOURCE_FILES) &: tools/course_actor_banks.py actors/group6.c actors/group10.c actors/group15.c actors/group17.c
	$(call print,Preparing course actor banks:,$<,$(COURSE_ACTOR_SOURCE_DIR))
	$(V)$(PYTHON) tools/course_actor_banks.py generate $(COURSE_ACTOR_SOURCE_DIR)

$(COURSE_ACTOR_OBJECTS): CFLAGS += -Iactors
$(COURSE_ACTOR_OBJECTS): | $(ACTOR_TEXTURES_INC_C)

$(BUILD_DIR)/actors/course_actor_banks/%.o: Makefile

$(BUILD_DIR)/actors/course_actor_banks/%.elf: SEGMENT_ADDRESS := 0x05000000
$(BUILD_DIR)/actors/course_actor_banks/bbh_group17.elf: SEGMENT_ADDRESS := 0x06000000
$(BUILD_DIR)/actors/course_actor_banks/grounds_group15.elf: SEGMENT_ADDRESS := 0x06000000

define course_actor_full_group_rule
$(COURSE_ACTOR_SOURCE_DIR)/$(1)_base.o $(COURSE_ACTOR_SOURCE_DIR)/$(1)_extra.o: | $(ACTOR_CI_$(2))
$(BUILD_DIR)/actors/$(2).elf: $(COURSE_ACTOR_SOURCE_DIR)/$(1)_base.o \
    $(COURSE_ACTOR_SOURCE_DIR)/$(1)_extra.o
	$$(call print,Linking full actor bank:,$(2),$$@)
	$$(V)$$(LD) -e 0 -Ttext=$$(SEGMENT_ADDRESS) -Map $$@.map -o $$@ $$^

$(BUILD_DIR)/actors/course_actor_banks/$(1).elf: \
    $(COURSE_ACTOR_SOURCE_DIR)/$(1)_base.o
	$$(call print,Linking course actor prefix:,$(1),$$@)
	$$(V)$$(LD) -e 0 -Ttext=$$(SEGMENT_ADDRESS) -Map $$@.map -o $$@ $$<

$(BUILD_DIR)/bin/$(1).bin: $(BUILD_DIR)/actors/course_actor_banks/$(1).elf \
    $(BUILD_DIR)/actors/$(2).bin tools/course_actor_banks.py Makefile actors/course_banks.mk
	$$(call print,Extracting course actor prefix:,$(1),$$@)
	$$(extract_verified_actor_prefix)
endef

$(eval $(call course_actor_full_group_rule,hmc_group6,group6))
$(eval $(call course_actor_full_group_rule,bbh_group17,group17))
$(eval $(call course_actor_full_group_rule,grounds_group10,group10))
$(eval $(call course_actor_full_group_rule,grounds_group15,group15))

