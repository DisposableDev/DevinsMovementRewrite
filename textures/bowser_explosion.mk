# Generate the animated Bowser flame textures from their original RGBA16 PNGs.
BOWSER_EXPLOSION_CI_INCLUDE := $(BUILD_DIR)/actors/bowser_flame/bowser_flame_ci.inc.c
BOWSER_EXPLOSION_PNGS := $(foreach frame,0 1 2 3 4 5 6 7 8 9 10 11 12 13,actors/bowser_flame/bowser_flame_$(frame).rgba16.png)

$(BOWSER_EXPLOSION_CI_INCLUDE): $(BOWSER_EXPLOSION_PNGS) tools/bowser_explosion.py $(N64GRAPHICS)
	$(call print,Generating lossless Bowser flame CI data:,$(words $(BOWSER_EXPLOSION_PNGS)) frames,$@)
	$(V)$(PYTHON) tools/bowser_explosion.py --n64graphics $(N64GRAPHICS) \
	    --source-dir actors/bowser_flame --output $@

$(BUILD_DIR)/actors/group12.o: $(BOWSER_EXPLOSION_CI_INCLUDE)
