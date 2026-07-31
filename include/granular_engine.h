#ifndef AMBIENT_N64_GRANULAR_ENGINE_H
#define AMBIENT_N64_GRANULAR_ENGINE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define GRANULAR_VOICE_COUNT 8
#define GRANULAR_MARKER_COUNT 64
#define GRANULAR_SCREEN_WIDTH 320

typedef struct {
    int center_x;
    int range;
    int pitch_semitones;
    int fine_cents;
    int pitch_deviation;
    int fine_deviation_cents;
    bool clock_sync;
    int bpm;
    int division;
    int interval_ms;
    int jitter_percent;
    int grain_count;
    int length_ms;
    int attack_percent;
    int release_percent;
    int gain_db;
    int volume_percent;
    int pan_percent;
    int pan_divergence;
    int live_pitch;
    int live_pan;
    bool gate;
} GranularConfig;

typedef struct {
    bool active;
    const int16_t *source;
    uint64_t position_q16;
    uint32_t step_q16;
    uint32_t length;
    uint32_t attack_samples;
    uint32_t release_samples;
    int32_t left_gain_q15;
    int32_t right_gain_q15;
} GranularVoice;

typedef struct {
    const int16_t *sample;
    uint32_t sample_count;
    uint32_t source_rate;
    uint32_t output_rate;
    GranularVoice voices[GRANULAR_VOICE_COUNT];
    int next_voice;
    int burst_center;
    int burst_remaining;
    int frames_until_grain;
    bool gate_repeat_pending;
    bool previous_gate;
    uint32_t random_state;
    uint64_t rendered_frames;
    uint32_t grains_launched;
    int markers[GRANULAR_MARKER_COUNT];
    volatile uint8_t marker_read;
    volatile uint8_t marker_write;
} GranularEngine;

int granular_interval_frames(int output_rate, bool synchronized, int bpm,
                             int denominator, int interval_ms);
int granular_range_offset(int range, uint32_t random_value);
uint32_t granular_pitch_step_q16(uint32_t source_rate, int output_rate,
                                 int semitones, int cents);

void granular_engine_init(GranularEngine *engine, uint32_t output_rate);
void granular_engine_seed(GranularEngine *engine, uint32_t seed);
void granular_engine_set_sample(GranularEngine *engine,
                                const int16_t *sample,
                                uint32_t sample_count,
                                uint32_t source_rate);
void granular_engine_stop(GranularEngine *engine);
void granular_engine_trigger(GranularEngine *engine, int center_x,
                             int grain_count);
void granular_engine_render(GranularEngine *engine,
                            int32_t *interleaved_stereo, size_t frames,
                            const GranularConfig *config);
bool granular_engine_pop_marker(GranularEngine *engine, int *x);
int granular_engine_active_voices(const GranularEngine *engine);

#endif
