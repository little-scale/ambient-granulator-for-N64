#ifndef AMBIENT_N64_STARTUP_H
#define AMBIENT_N64_STARTUP_H

#include <stdbool.h>
#include <stdint.h>

#define STARTUP_STATE_BLOCK_SIZE 8

uint32_t startup_mix_seed(uint32_t value);
uint32_t startup_advance_seed(uint32_t previous_seed, uint32_t entropy);
uint32_t startup_sample_index(uint32_t seed, uint32_t sample_count);
uint32_t startup_sample_index_avoiding(uint32_t seed, uint32_t sample_count,
                                       int previous_index);
uint32_t startup_playhead_x(uint32_t seed, uint32_t screen_width);
void startup_state_encode(uint8_t block[STARTUP_STATE_BLOCK_SIZE],
                          uint32_t seed, uint8_t sample_index);
bool startup_state_decode(
    const uint8_t block[STARTUP_STATE_BLOCK_SIZE],
    uint32_t *seed, uint8_t *sample_index);

#endif
