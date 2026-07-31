#ifndef AMBIENT_N64_EFFECTS_H
#define AMBIENT_N64_EFFECTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define EFFECTS_FDN_LINES 4
#define EFFECTS_FDN_MAX_DELAY 12000

typedef struct {
    int wet_percent;
    int feedback_tenths_percent;
    int size_percent;
    int damping_percent;
    bool freeze;
    int highpass_hz;
    int lowpass_hz;
} EffectsConfig;

typedef struct {
    int32_t previous_input;
    int32_t highpass_output;
    int32_t lowpass_output;
} EffectsFilterState;

typedef struct {
    int32_t *delay;
    int positions[EFFECTS_FDN_LINES];
    int lengths[EFFECTS_FDN_LINES];
    int32_t damped[EFFECTS_FDN_LINES];
    EffectsFilterState filters[2];
    int sample_rate;
    int configured_size;
    int configured_damping;
    int configured_highpass;
    int configured_lowpass;
    int damping_q15;
    int highpass_alpha_q15;
    int lowpass_alpha_q15;
    uint16_t peak_left;
    uint16_t peak_right;
    uint16_t held_peak_left;
    uint16_t held_peak_right;
    uint32_t hold_frames;
    bool initialized;
} EffectsState;

bool effects_init(EffectsState *state, int sample_rate);
void effects_reset(EffectsState *state);
void effects_process(EffectsState *state,
                     const int32_t *input_interleaved_stereo,
                     int16_t *output_interleaved_stereo,
                     size_t frames,
                     const EffectsConfig *config);
void effects_close(EffectsState *state);
int effects_lowpass_alpha_q15(int cutoff_hz, int sample_rate);
int effects_highpass_alpha_q15(int cutoff_hz, int sample_rate);

#endif

