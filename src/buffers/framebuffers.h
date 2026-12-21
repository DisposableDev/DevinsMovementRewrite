#ifndef FRAMEBUFFERS_H
#define FRAMEBUFFERS_H

#include <PR/ultratypes.h>

#include "config.h"
#include "types.h"

// DP completion publishes frames before the game may reclaim the other VI buffer.
#if VIDEO_LOW_LATENCY && !defined(UNLOCK_FPS)
#define FRAMEBUFFER_COUNT 2
#else
#define FRAMEBUFFER_COUNT 3
#endif

extern RGBA16 gFramebuffers[FRAMEBUFFER_COUNT][SCREEN_WIDTH * SCREEN_HEIGHT];
#define gFramebuffer0 gFramebuffers[0]
#define gFramebuffer1 gFramebuffers[1]

#endif // FRAMEBUFFERS_H
