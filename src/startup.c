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

int startup_pitch_semitones(uint32_t seed)
{
    static const int choices[] = { -7, 0, 7, 12 };
    uint32_t index = bounded_choice(
        startup_mix_seed(seed ^ UINT32_C(0x50495443)),
        (uint32_t)(sizeof(choices) / sizeof(choices[0])));
    return choices[index];
}

uint32_t kiosk_interval_seconds(uint32_t seed)
{
    return 30U + bounded_choice(
        startup_mix_seed(seed ^ UINT32_C(0x54494D45)), 31);
}

int kiosk_pitch_semitones(uint32_t seed)
{
    static const int choices[] = { -12, -7, 0, 7, 12 };
    uint32_t index = bounded_choice(
        startup_mix_seed(seed ^ UINT32_C(0x4B505443)),
        (uint32_t)(sizeof(choices) / sizeof(choices[0])));
    return choices[index];
}

void kiosk_plan(uint32_t seed, uint32_t sample_count, int previous_index,
                uint32_t screen_width, KioskPlan *plan)
{
    plan->sample_index = startup_sample_index_avoiding(
        startup_mix_seed(seed ^ UINT32_C(0x4B53414D)),
        sample_count, previous_index);
    plan->playhead_x = startup_playhead_x(
        startup_mix_seed(seed ^ UINT32_C(0x4B504F53)),
        screen_width);
    plan->interval_seconds = kiosk_interval_seconds(seed);
    plan->pitch_semitones = kiosk_pitch_semitones(seed);
}

static bool outside_deadzone(int value)
{
    return value <= -12 || value >= 12;
}

bool kiosk_controller_activity(uint16_t buttons, int stick_x, int stick_y,
                               int cstick_x, int cstick_y,
                               int analog_l, int analog_r)
{
    return buttons != 0
        || outside_deadzone(stick_x)
        || outside_deadzone(stick_y)
        || outside_deadzone(cstick_x)
        || outside_deadzone(cstick_y)
        || analog_l >= 12
        || analog_r >= 12;
}

bool startup_texture_ready(uint32_t grains_launched,
                           uint32_t grain_target,
                           int burst_remaining,
                           int active_voices,
                           bool gate_repeat_pending)
{
    return grains_launched >= grain_target
        && burst_remaining <= 0
        && active_voices <= 0
        && !gate_repeat_pending;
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
