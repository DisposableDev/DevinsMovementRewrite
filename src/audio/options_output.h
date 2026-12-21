#ifndef AUDIO_OPTIONS_OUTPUT_H
#define AUDIO_OPTIONS_OUTPUT_H

#include <PR/ultratypes.h>

void audio_options_output_reset(void);
// index must be in [0, NUMAIBUFFERS); begin when rendering reuses the slot.
void audio_options_output_begin(s32 index);
// Prepare a completed, unqueued slot once, including CPU cache publication.
// Safe to retry before AI submission; this function does not enqueue DMA.
void audio_options_output_prepare(s32 index);

#endif
