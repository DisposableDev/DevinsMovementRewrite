#ifndef BOOT_PROMPT_H
#define BOOT_PROMPT_H

#include <PR/ultratypes.h>

s32 update_boot_video_prompt(void);
s32 lvl_finish_boot_splash(s16 arg, s32 unused);
void draw_startup_prompt(const char *first, const char *second, const char *third, s32 asking, s32 yes,
                         s32 ready, u8 alpha);

#endif
