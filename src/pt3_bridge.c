#include "pt3_bridge.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define main libpt3_reader_unused_main
#include "../third_party/libpt3/pt3_reader_zxssk.c"
#undef main

#define main libpt3_ay_unused_main
#include "../third_party/libpt3/ay_render_ayemu.c"
#undef main

struct Pt3Context {
    PT3Player player[2];
    ayemu_ay_t ay[2];
    uint8_t* module_data[2];
    uint32_t module_size[2];
    int active_players;
    int sample_rate;
    int samples_per_tick;
    int samples_to_next_tick;
    float dry_level;
    float warm_level;
    // State for simple one-pole low-pass "warmth" layer.
    float low_l;
    float low_r;
};

static int16_t clamp_s16(float value) {
    if (value > 32767.0f) {
        return 32767;
    }
    if (value < -32768.0f) {
        return -32768;
    }
    return (int16_t)value;
}

static bool pt3_init_player(
    Pt3Context* context,
    int index,
    const uint8_t* data,
    size_t size) {
    if (data == NULL || size == 0) {
        return false;
    }

    context->module_data[index] = (uint8_t*)malloc(size);
    if (context->module_data[index] == NULL) {
        return false;
    }
    memcpy(context->module_data[index], data, size);
    context->module_size[index] = (uint32_t)size;

    if (!PT3Player_Init(
            &context->player[index],
            context->module_data[index],
            context->module_size[index])) {
        return false;
    }

    ayemu_init(&context->ay[index], context->sample_rate, 2, 16);
    return true;
}

Pt3Context* pt3_create(
    const uint8_t* module_a,
    size_t module_a_size,
    const uint8_t* module_b,
    size_t module_b_size,
    int sample_rate) {
    Pt3Context* context = (Pt3Context*)calloc(1, sizeof(Pt3Context));
    if (context == NULL) {
        return NULL;
    }

    context->sample_rate = sample_rate;
    context->samples_per_tick = sample_rate / 50;
    context->samples_to_next_tick = 0;
    context->dry_level = 0.62f;
    context->warm_level = 0.88f;

    if (!pt3_init_player(context, 0, module_a, module_a_size)) {
        pt3_destroy(context);
        return NULL;
    }
    context->active_players = 1;

    if (pt3_init_player(context, 1, module_b, module_b_size)) {
        context->active_players = 2;
    }
    return context;
}

void pt3_destroy(Pt3Context* context) {
    if (context == NULL) {
        return;
    }
    for (int i = 0; i < 2; ++i) {
        free(context->module_data[i]);
        context->module_data[i] = NULL;
    }
    free(context);
}

void pt3_set_tone(Pt3Context* context, float dry_level, float warm_level) {
    if (context == NULL) {
        return;
    }
    context->dry_level = dry_level;
    context->warm_level = warm_level;
}

bool pt3_render(Pt3Context* context, int16_t* output, int frame_count) {
    if (context == NULL || output == NULL || frame_count <= 0 ||
        context->active_players <= 0 || context->samples_per_tick <= 0) {
        return false;
    }

    // Blend in a soft low-passed component, then apply tanh saturation
    // to tame peaks and emulate less sterile digital output.
    const float warm_alpha = 0.072f;
    const float normalizer = 1.0f / (float)context->active_players;

    for (int frame = 0; frame < frame_count; ++frame) {
        if (context->samples_to_next_tick <= 0) {
            for (int i = 0; i < context->active_players; ++i) {
                PT3Player_Step(&context->player[i]);
                ayemu_set_regs(
                    &context->ay[i],
                    (unsigned char*)context->player[i].regs[0]);
            }
            context->samples_to_next_tick = context->samples_per_tick;
        }
        --context->samples_to_next_tick;

        int mixed_l = 0;
        int mixed_r = 0;

        for (int i = 0; i < context->active_players; ++i) {
            const int sample = ayemu_mix(&context->ay[i]);
            mixed_l += (int16_t)(sample & 0xFFFF);
            mixed_r += (int16_t)((sample >> 16) & 0xFFFF);
        }

        float left = (float)mixed_l * normalizer;
        float right = (float)mixed_r * normalizer;

        context->low_l += warm_alpha * (left - context->low_l);
        context->low_r += warm_alpha * (right - context->low_r);

        left = left * context->dry_level + context->low_l * context->warm_level;
        right = right * context->dry_level + context->low_r * context->warm_level;

        left = tanhf(left / 24000.0f) * 26000.0f;
        right = tanhf(right / 24000.0f) * 26000.0f;

        output[frame * 2] = clamp_s16(left);
        output[frame * 2 + 1] = clamp_s16(right);
    }

    return true;
}

