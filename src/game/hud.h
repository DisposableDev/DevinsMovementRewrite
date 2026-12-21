#ifndef HUD_H
#define HUD_H

#include <PR/ultratypes.h>
#include <PR/gbi.h>

#define HUD_POWER_METER_X 140
#define HUD_POWER_METER_EMPHASIZED_Y 166
#define HUD_POWER_METER_Y 200
#define HUD_POWER_METER_HIDDEN_Y 300

#define HUD_TOP_Y 209
#define HUD_BOTTOM_Y 19 // Same height as the Lakitu icon

#define HUD_COINS_X 176
#define HUD_STARS_X 72  // This starts counting from the right edge
#define HUD_CAMERA_X 48 // This starts counting from the right edge

// Below the counters and clear of the input display and power meter.
#define HUD_BADGES_X (HUD_POWER_METER_X + 38)
#define HUD_BADGES_TOP 64
#define HUD_ELIGIBILITY_BADGES_X 180
#define HUD_ELIGIBILITY_BADGES_TOP 35
#define HUD_RACE_BADGES_TOP 57
// Pack the timer and badges closer together above the pause heading.
#define HUD_PAUSE_RACE_SHIFT 6

enum PowerMeterAnimation {
    POWER_METER_HIDDEN,
    POWER_METER_EMPHASIZED,
    POWER_METER_DEEMPHASIZING,
    POWER_METER_HIDING,
    POWER_METER_VISIBLE
};

#ifdef BREATH_METER
enum BreathMeterAnimation {
    BREATH_METER_HIDDEN,
    BREATH_METER_SHOWING,
    BREATH_METER_HIDING,
    BREATH_METER_VISIBLE
};
#endif

enum CameraHUDLUT {
    GLYPH_CAM_CAMERA,
    GLYPH_CAM_MARIO_HEAD,
    GLYPH_CAM_LAKITU_HEAD,
    GLYPH_CAM_FIXED,
    GLYPH_CAM_ARROW_UP,
    GLYPH_CAM_ARROW_DOWN
};

struct MarioState;

void draw_sprite(Gfx **dl, const void *texture, s32 dlImgFormat, s32 dlImgSize, s32 bilerp,
                 u32 textureWidth, u32 textureHeight, f32 x, f32 y, f32 displayWidth,
                 f32 displayHeight);
void set_hud_camera_status(s16 status);
void hud_reset_auto_visibility(void);
void hud_update_auto_visibility(struct MarioState *m);
void hud_reveal_counters(void);
void hud_reveal_for_spawned_star(void);
void hud_reveal_cap_timer(void);
void hud_reveal_after_pause(void);
s16 hud_counter_offset_x(void);
void render_hud(void);

#endif // HUD_H
