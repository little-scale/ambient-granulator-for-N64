#include "startup.h"

static uint32_t bounded_choice(uint32_t value, uint32_t count)
{
    if (count == 0)
        return 0;
    return (uint32_t)(((uint64_t)value * count) >> 32);
}

uint32_t startup_mix_seed(uint32_t value)
{
    value ^= value >> 16;
    value *= UINT32_C(0x7FEB352D);
    value ^= value >> 15;
    value *= UINT32_C(0x846CA68B);
    value ^= value >> 16;
    return value != 0 ? value : UINT32_C(0x6D2B79F5);
}

uint32_t startup_advance_seed(uint32_t previous_seed, uint32_t entropy)
{
    return startup_mix_seed(previous_seed ^ entropy
                          ^ UINT32_C(0x9E3779B9));
}

uint32_t startup_sample_index(uint32_t seed, uint32_t sample_count)
{
    return bounded_choice(
        startup_mix_seed(seed ^ UINT32_C(0x53414D50)), sample_count);
}

uint32_t startup_sample_index_avoiding(uint32_t seed, uint32_t sample_count,
                                       int previous_index)
{
    if (sample_count <= 1
            || previous_index < 0
            || (uint32_t)previous_index >= sample_count)
        return startup_sample_index(seed, sample_count);

    uint32_t choice = bounded_choice(
        startup_mix_seed(seed ^ UINT32_C(0x53414D50)),
        sample_count - 1);
    if (choice >= (uint32_t)previous_index)
        choice++;
    return choice;
}

uint32_t startup_playhead_x(uint32_t seed, uint32_t screen_width)
{
    return bounded_choice(
        startup_mix_seed(seed ^ UINT32_C(0x504F534E)), screen_width);
}

void startup_state_encode(uint8_t block[STARTUP_STATE_BLOCK_SIZE],
                          uint32_t seed, uint8_t sample_index)
{
    block[0] = 'N';
    block[1] = '6';
    block[2] = 'G';
    block[3] = sample_index;
    block[4] = (uint8_t)seed;
    block[5] = (uint8_t)(seed >> 8);
    block[6] = (uint8_t)(seed >> 16);
    block[7] = (uint8_t)(seed >> 24);
}

bool startup_state_decode(
    const uint8_t block[STARTUP_STATE_BLOCK_SIZE],
    uint32_t *seed, uint8_t *sample_index)
{
    if (block[0] != 'N' || block[1] != '6' || block[2] != 'G')
        return false;

    *sample_index = block[3];
    *seed = (uint32_t)block[4]
          | ((uint32_t)block[5] << 8)
          | ((uint32_t)block[6] << 16)
          | ((uint32_t)block[7] << 24);
    return *seed != 0;
}
