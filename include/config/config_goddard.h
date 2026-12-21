#pragma once

/********************
 * GODDARD SETTINGS *
 ********************/

/**
 * Enables Goddard (the Mario head).
 */
#if defined(DISABLE_ALL) && !defined(APLAY_BUILD)
#define KEEP_MARIO_HEAD
#endif

/**
 * Enables the Goddard easter egg from Shindou (has no effect if KEEP_MARIO_HEAD is disabled).
 */
#define GODDARD_EASTER_EGG

/**
 * Disables the demo that plays when idle on the start screen (has no effect if KEEP_MARIO_HEAD is
 * disabled).
 */
#define DISABLE_DEMO
