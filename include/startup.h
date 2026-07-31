#ifndef AMBIENT_N64_STARTUP_H
#define AMBIENT_N64_STARTUP_H

#include <stdbool.h>
#include <stdint.h>

#define STARTUP_STATE_BLOCK_SIZE 8

typedef struct {
    uint32_t sample_index;
    uint32_t playhead_x;
    uint32_t interval_seconds;
    int pitch_semitones;
} KioskPlan;

uint32_t startup_mix_seed(uint32_t value);
uint32_t startup_advance_seed(uint32_t previous_seed, uint32_t entropy);
uint32_t startup_sample_index(uint32_t seed, uint32_t sample_count);
uint32_t startup_sample_index_avoiding(uint32_t seed, uint32_t sample_count,
                                       int previous_index);
uint32_t startup_playhead_x(uint32_t seed, uint32_t screen_width);
int startup_pitch_semitones(uint32_t seed);
uint32_t kiosk_interval_seconds(uint32_t seed);
int kiosk_pitch_semitones(uint32_t seed);
void kiosk_plan(uint32_t seed, uint32_t sample_count, int previous_index,
                uint32_t screen_width, KioskPlan *plan);
bool kiosk_controller_activity(uint16_t buttons, int stick_x, int stick_y,
                               int cstick_x, int cstick_y,
                               int analog_l, int analog_r);
bool startup_texture_ready(uint32_t grains_launched,
                           uint32_t grain_target,
                           int burst_remaining,
                           int active_voices,
                           bool gate_repeat_pending);
void startup_state_encode(uint8_t block[STARTUP_STATE_BLOCK_SIZE],
                          uint32_t seed, uint8_t sample_index);
bool startup_state_decode(
    const uint8_t block[STARTUP_STATE_BLOCK_SIZE],
    uint32_t *seed, uint8_t *sample_index);

#endif
