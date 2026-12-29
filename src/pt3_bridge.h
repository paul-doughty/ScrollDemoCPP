#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct Pt3Context Pt3Context;

#ifdef __cplusplus
extern "C" {
#endif

Pt3Context* pt3_create(
    const uint8_t* module_a,
    size_t module_a_size,
    const uint8_t* module_b,
    size_t module_b_size,
    int sample_rate);

/**
 * Releases all PT3/AY resources created by pt3_create.
 */
void pt3_destroy(Pt3Context* context);

/**
 * Adjusts tone shaping blend:
 * - dry_level controls direct AY sample level.
 * - warm_level controls low-pass reinforcement level.
 */
void pt3_set_tone(Pt3Context* context, float dry_level, float warm_level);

/**
 * Renders `frame_count` stereo frames into interleaved PCM16 output.
 * Returns false for invalid input or uninitialized playback state.
 */
bool pt3_render(Pt3Context* context, int16_t* output, int frame_count);

#ifdef __cplusplus
}
#endif

