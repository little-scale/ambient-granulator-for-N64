#include "effects.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

static int clamp_int(int value, int minimum, int maximum)
{
    if (value < minimum)
        return minimum;
    if (value > maximum)
        return maximum;
    return value;
}

static int32_t clamp_s16_wide(int64_t value)
{
    if (value > 32767)
        return 32767;
    if (value < -32768)
        return -32768;
    return (int32_t)value;
}

int effects_lowpass_alpha_q15(int cutoff_hz, int sample_rate)
{
    if (cutoff_hz <= 0 || sample_rate <= 0)
        return 0;
    double omega = 2.0 * 3.14159265358979323846 * cutoff_hz;
    double alpha = omega / (sample_rate + omega);
    return clamp_int((int)(alpha * 32768.0 + 0.5), 1, 32767);
}

int effects_highpass_alpha_q15(int cutoff_hz, int sample_rate)
{
    if (cutoff_hz <= 0 || sample_rate <= 0)
        return 32767;
    double omega = 2.0 * 3.14159265358979323846 * cutoff_hz;
    double alpha = sample_rate / (sample_rate + omega);
    return clamp_int((int)(alpha * 32768.0 + 0.5), 1, 32767);
}

static void configure(EffectsState *state, const EffectsConfig *config)
{
    static const int base_ms[EFFECTS_FDN_LINES] = { 71, 101, 137, 179 };
    int size = clamp_int(config->size_percent, 0, 100);
    if (size != state->configured_size) {
        int scale = 55 + size;
        for (int line = 0; line < EFFECTS_FDN_LINES; ++line) {
            int length = state->sample_rate * base_ms[line] * scale
                       / 100000;
            length = clamp_int(length, 17, EFFECTS_FDN_MAX_DELAY);
            state->lengths[line] = length;
            if (state->positions[line] >= length)
                state->positions[line] = 0;
        }
        state->configured_size = size;
    }

    int damping = clamp_int(config->damping_percent, 0, 100);
    if (damping != state->configured_damping) {
        state->damping_q15 = 32767 - damping * 294;
        state->damping_q15 = clamp_int(state->damping_q15, 2048, 32767);
        state->configured_damping = damping;
    }

    int highpass = clamp_int(config->highpass_hz, 0, 4000);
    if (highpass != state->configured_highpass) {
        state->highpass_alpha_q15 = effects_highpass_alpha_q15(
            highpass, state->sample_rate);
        state->configured_highpass = highpass;
    }
    int lowpass = clamp_int(config->lowpass_hz, 200, 8000);
    if (lowpass != state->configured_lowpass) {
        state->lowpass_alpha_q15 = effects_lowpass_alpha_q15(
            lowpass, state->sample_rate);
        state->configured_lowpass = lowpass;
    }
}

bool effects_init(EffectsState *state, int sample_rate)
{
    memset(state, 0, sizeof(*state));
    if (sample_rate < 8000)
        return false;
    state->delay = calloc((size_t)EFFECTS_FDN_LINES
                          * EFFECTS_FDN_MAX_DELAY, sizeof(*state->delay));
    if (state->delay == NULL)
        return false;
    state->sample_rate = sample_rate;
    state->configured_size = -1;
    state->configured_damping = -1;
    state->configured_highpass = -1;
    state->configured_lowpass = -1;
    state->initialized = true;
    return true;
}

void effects_reset(EffectsState *state)
{
    if (state == NULL || !state->initialized)
        return;
    memset(state->delay, 0, (size_t)EFFECTS_FDN_LINES
           * EFFECTS_FDN_MAX_DELAY * sizeof(*state->delay));
    memset(state->positions, 0, sizeof(state->positions));
    memset(state->damped, 0, sizeof(state->damped));
    memset(state->filters, 0, sizeof(state->filters));
    state->peak_left = 0;
    state->peak_right = 0;
    state->held_peak_left = 0;
    state->held_peak_right = 0;
    state->hold_frames = 0;
}

static int32_t delay_read(const EffectsState *state, int line)
{
    return state->delay[(size_t)line * EFFECTS_FDN_MAX_DELAY
                        + (size_t)state->positions[line]];
}

static void delay_write(EffectsState *state, int line, int32_t value)
{
    state->delay[(size_t)line * EFFECTS_FDN_MAX_DELAY
                 + (size_t)state->positions[line]] = value;
    state->positions[line]++;
    if (state->positions[line] >= state->lengths[line])
        state->positions[line] = 0;
}

static int32_t filter_sample(EffectsState *state, int channel,
                             int32_t input, const EffectsConfig *config)
{
    EffectsFilterState *filter = &state->filters[channel];
    int32_t sample = input;
    if (config->highpass_hz > 0) {
        int64_t value = (int64_t)state->highpass_alpha_q15
                      * (filter->highpass_output
                         + sample - filter->previous_input);
        filter->previous_input = sample;
        filter->highpass_output = (int32_t)(value >> 15);
        sample = filter->highpass_output;
    } else {
        filter->previous_input = sample;
        filter->highpass_output = sample;
    }
    if (config->lowpass_hz < 8000) {
        filter->lowpass_output += (int32_t)(
            ((int64_t)(sample - filter->lowpass_output)
             * state->lowpass_alpha_q15) >> 15);
        sample = filter->lowpass_output;
    } else {
        filter->lowpass_output = sample;
    }
    return sample;
}

void effects_process(EffectsState *state,
                     const int32_t *input_interleaved_stereo,
                     int16_t *output_interleaved_stereo,
                     size_t frames,
                     const EffectsConfig *config)
{
    if (state == NULL || !state->initialized)
        return;
    configure(state, config);
    int wet = clamp_int(config->wet_percent, 0, 100);
    int dry = 100 - wet;
    int feedback_q15 = config->freeze ? 32768
        : clamp_int(config->feedback_tenths_percent, 0, 999) * 32767 / 1000;
    uint16_t peak_left = 0;
    uint16_t peak_right = 0;

    for (size_t frame = 0; frame < frames; ++frame) {
        int32_t input_left = input_interleaved_stereo[frame * 2U];
        int32_t input_right = input_interleaved_stereo[frame * 2U + 1U];
        int32_t line[EFFECTS_FDN_LINES];
        for (int index = 0; index < EFFECTS_FDN_LINES; ++index) {
            int32_t value = delay_read(state, index);
            if (config->freeze) {
                state->damped[index] = value;
            } else {
                state->damped[index] += (int32_t)(
                    ((int64_t)(value - state->damped[index])
                     * state->damping_q15) >> 15);
            }
            line[index] = state->damped[index];
        }

        int64_t h0 = ((int64_t)line[0] + line[1] + line[2] + line[3]) >> 1;
        int64_t h1 = ((int64_t)line[0] - line[1] + line[2] - line[3]) >> 1;
        int64_t h2 = ((int64_t)line[0] + line[1] - line[2] - line[3]) >> 1;
        int64_t h3 = ((int64_t)line[0] - line[1] - line[2] + line[3]) >> 1;

        int32_t encoded[EFFECTS_FDN_LINES] = { 0, 0, 0, 0 };
        if (!config->freeze) {
            encoded[0] = (input_left + input_right) >> 1;
            encoded[1] = (input_left - input_right) >> 1;
            encoded[2] = (-input_left + input_right) >> 1;
            encoded[3] = (-input_left - input_right) >> 1;
        }
        int64_t mixed[EFFECTS_FDN_LINES] = { h0, h1, h2, h3 };
        for (int index = 0; index < EFFECTS_FDN_LINES; ++index) {
            int64_t value = encoded[index]
                          + ((mixed[index] * feedback_q15) >> 15);
            delay_write(state, index, clamp_s16_wide(value));
        }

        int32_t wet_left = (int32_t)(((int64_t)line[0] + line[1]
                                      - line[2] - line[3]) >> 1);
        int32_t wet_right = (int32_t)(((int64_t)line[0] - line[1]
                                       + line[2] - line[3]) >> 1);
        int32_t left = (input_left * dry + wet_left * wet) / 100;
        int32_t right = (input_right * dry + wet_right * wet) / 100;
        left = filter_sample(state, 0, left, config);
        right = filter_sample(state, 1, right, config);
        left = clamp_s16_wide(left);
        right = clamp_s16_wide(right);
        output_interleaved_stereo[frame * 2U] = (int16_t)left;
        output_interleaved_stereo[frame * 2U + 1U] = (int16_t)right;
        uint16_t absolute_left = (uint16_t)(left < 0 ? -left : left);
        uint16_t absolute_right = (uint16_t)(right < 0 ? -right : right);
        if (absolute_left > peak_left)
            peak_left = absolute_left;
        if (absolute_right > peak_right)
            peak_right = absolute_right;
    }

    state->peak_left = peak_left;
    state->peak_right = peak_right;
    if (peak_left >= state->held_peak_left || state->hold_frames == 0)
        state->held_peak_left = peak_left;
    if (peak_right >= state->held_peak_right || state->hold_frames == 0)
        state->held_peak_right = peak_right;
    if (state->hold_frames > (uint32_t)state->sample_rate * 2U)
        state->hold_frames = 0;
    else
        state->hold_frames += (uint32_t)frames;
}

void effects_close(EffectsState *state)
{
    if (state == NULL)
        return;
    free(state->delay);
    memset(state, 0, sizeof(*state));
}
