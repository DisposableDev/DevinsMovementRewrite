#pragma once

/*********************
 * CUTSCENE SETTINGS *
 *********************/

/************************
 * -- CUTSCENE SKIPS -- *
 ************************/

/**
 * Skips the peach letter cutscene.
 */
#define PEACH_SKIP

// Keep direct startup for developer and aplay builds.
#if !defined(DISABLE_ALL) || defined(APLAY_BUILD)
#define SKIP_TITLE_SCREEN
#define SKIP_FILE_SELECT
#endif
