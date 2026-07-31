#include "effects.h"
#include "granular_engine.h"
#include "parameters.h"
#include "sample_bank.h"
#include "startup.h"

#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void test_parameters(void)
{
    ParameterState state;
    parameters_reset(&state);
    assert(state.value[PARAM_RANGE] == 24);
    assert(state.value[PARAM_BPM] == 98);
    assert(state.value[PARAM_GRAINS] == 8);
    assert(state.value[PARAM_REVERB_FEEDBACK] == 999);
    assert(state.value[PARAM_LOWPASS] == 8000);

    for (int i = 0; i < 100; ++i)
        parameters_nudge(&state, PARAM_PITCH, 12);
    assert(state.value[PARAM_PITCH] == 24);
    for (int i = 0; i < 100; ++i)
        parameters_nudge(&state, PARAM_PITCH, -12);
    assert(state.value[PARAM_PITCH] == -24);

    assert(parameters_move(PARAM_RANGE, 1, 0) == PARAM_LENGTH);
    assert(parameters_move(PARAM_RANGE, 0, -1) == PARAM_GRAINS);
    char text[16];
    parameters_format(&state, PARAM_REVERB_FEEDBACK, text, sizeof(text));
    assert(strcmp(text, "99.9%") == 0);
}

static void test_random_startup(void)
{
    bool sample_seen[5] = { false };
    bool position_seen[320] = { false };
    int distinct_positions = 0;
    uint8_t block[STARTUP_STATE_BLOCK_SIZE];
    uint32_t decoded_seed;
    uint8_t decoded_sample;

    assert(startup_mix_seed(0) != 0);
    assert(startup_mix_seed(1) != startup_mix_seed(2));
    assert(startup_advance_seed(1, 2)
           != startup_advance_seed(startup_advance_seed(1, 2), 2));
    assert(startup_sample_index(1234, 0) == 0);
    assert(startup_playhead_x(1234, 0) == 0);
    assert(startup_sample_index_avoiding(1234, 1, 0) == 0);

    for (uint32_t seed = 0; seed < 1000; ++seed) {
        uint32_t sample = startup_sample_index(seed, 5);
        uint32_t position = startup_playhead_x(seed, 320);
        assert(sample < 5);
        assert(position < 320);
        sample_seen[sample] = true;
        if (!position_seen[position]) {
            position_seen[position] = true;
            distinct_positions++;
        }
    }
    for (int index = 0; index < 5; ++index)
        assert(sample_seen[index]);
    assert(distinct_positions > 250);

    for (int previous = 0; previous < 5; ++previous) {
        bool alternative_seen[5] = { false };
        for (uint32_t seed = 0; seed < 1000; ++seed) {
            uint32_t sample = startup_sample_index_avoiding(
                seed, 5, previous);
            assert(sample < 5);
            assert(sample != (uint32_t)previous);
            alternative_seen[sample] = true;
        }
        for (int index = 0; index < 5; ++index)
            assert(alternative_seen[index] == (index != previous));
    }

    startup_state_encode(block, UINT32_C(0x1234ABCD), 3);
    assert(startup_state_decode(block, &decoded_seed, &decoded_sample));
    assert(decoded_seed == UINT32_C(0x1234ABCD));
    assert(decoded_sample == 3);
    block[0] ^= 1;
    assert(!startup_state_decode(block, &decoded_seed, &decoded_sample));
}

static void test_timing_and_position(void)
{
    assert(granular_interval_frames(32000, false, 98, 8, 120) == 3840);
    assert(granular_interval_frames(32000, true, 120, 8, 999) == 8000);
    for (uint32_t value = 0; value < 10000; ++value) {
        int bipolar = granular_range_offset(24, value);
        int forward = granular_range_offset(-24, value);
        assert(bipolar >= -24 && bipolar <= 24);
        assert(forward >= 0 && forward <= 24);
        assert(granular_range_offset(0, value) == 0);
    }
    uint32_t base = granular_pitch_step_q16(32000, 32000, 0, 0);
    uint32_t octave = granular_pitch_step_q16(32000, 32000, 12, 0);
    uint32_t down = granular_pitch_step_q16(32000, 32000, -12, 0);
    assert(base == 65536);
    assert(labs((long)octave - 131072L) <= 1);
    assert(labs((long)down - 32768L) <= 1);
}

static GranularConfig default_granular_config(void)
{
    GranularConfig config = {
        .center_x = 160,
        .range = 24,
        .pitch_semitones = 0,
        .fine_cents = 0,
        .pitch_deviation = 0,
        .fine_deviation_cents = 0,
        .clock_sync = false,
        .bpm = 98,
        .division = 0,
        .interval_ms = 20,
        .jitter_percent = 0,
        .grain_count = 4,
        .length_ms = 100,
        .attack_percent = 10,
        .release_percent = 20,
        .gain_db = 0,
        .volume_percent = 100,
        .pan_percent = 0,
        .pan_divergence = 0,
        .live_pitch = 0,
        .live_pan = 0,
        .gate = false,
    };
    return config;
}

static void test_granular_engine(void)
{
    enum { RATE = 32000, SAMPLE_COUNT = 32000, FRAMES = 8192 };
    int16_t *sample = malloc(SAMPLE_COUNT * sizeof(*sample));
    int32_t *output = malloc(FRAMES * 2 * sizeof(*output));
    assert(sample != NULL && output != NULL);
    for (int i = 0; i < SAMPLE_COUNT; ++i)
        sample[i] = (int16_t)(sin(i * 2.0 * 3.141592653589793 / 97.0)
                             * 20000.0);

    GranularEngine engine;
    granular_engine_init(&engine, RATE);
    granular_engine_set_sample(&engine, sample, SAMPLE_COUNT, RATE);
    GranularConfig config = default_granular_config();
    config.pan_percent = -100;
    granular_engine_trigger(&engine, 160, config.grain_count);
    granular_engine_render(&engine, output, FRAMES, &config);
    int64_t left_energy = 0;
    int64_t right_energy = 0;
    for (int i = 0; i < FRAMES; ++i) {
        left_energy += llabs(output[i * 2]);
        right_energy += llabs(output[i * 2 + 1]);
    }
    assert(engine.grains_launched == 4);
    assert(left_energy > 1000000);
    assert(right_energy == 0);
    int marker_count = 0;
    int marker;
    while (granular_engine_pop_marker(&engine, &marker)) {
        assert(marker >= 136 && marker <= 184);
        marker_count++;
    }
    assert(marker_count == 4);
    free(output);
    free(sample);
}

static void test_gate_burst_spacing(void)
{
    enum { RATE = 32000, SAMPLE_COUNT = 32000 };
    int16_t *sample = calloc(SAMPLE_COUNT, sizeof(*sample));
    int32_t *output = calloc(640 * 2, sizeof(*output));
    assert(sample != NULL && output != NULL);
    GranularEngine engine;
    granular_engine_init(&engine, RATE);
    granular_engine_set_sample(&engine, sample, SAMPLE_COUNT, RATE);
    GranularConfig config = default_granular_config();
    config.gate = true;
    config.grain_count = 2;
    config.interval_ms = 20;

    granular_engine_render(&engine, output, 1, &config);
    assert(engine.grains_launched == 1);
    granular_engine_render(&engine, output, 639, &config);
    assert(engine.grains_launched == 1);
    granular_engine_render(&engine, output, 1, &config);
    assert(engine.grains_launched == 2);
    assert(engine.gate_repeat_pending);
    granular_engine_render(&engine, output, 639, &config);
    assert(engine.grains_launched == 2);
    granular_engine_render(&engine, output, 1, &config);
    assert(engine.grains_launched == 3);

    config.gate = false;
    granular_engine_render(&engine, output, 640, &config);
    assert(engine.grains_launched == 4);
    assert(!engine.gate_repeat_pending);
    granular_engine_render(&engine, output, 640, &config);
    assert(engine.grains_launched == 4);

    free(output);
    free(sample);
}

static void test_pitch_changes_grain_duration(void)
{
    enum { RATE = 32000, SAMPLE_COUNT = 32000 };
    int16_t *sample = malloc(SAMPLE_COUNT * sizeof(*sample));
    int32_t *output = calloc(3201 * 2, sizeof(*output));
    assert(sample != NULL && output != NULL);
    for (int index = 0; index < SAMPLE_COUNT; ++index)
        sample[index] = 1000;

    GranularEngine engine;
    GranularConfig config = default_granular_config();
    config.grain_count = 1;
    config.length_ms = 100;
    granular_engine_init(&engine, RATE);
    granular_engine_set_sample(&engine, sample, SAMPLE_COUNT, RATE);
    granular_engine_trigger(&engine, 160, 1);
    granular_engine_render(&engine, output, 3201, &config);
    assert(granular_engine_active_voices(&engine) == 0);

    config.pitch_semitones = 12;
    granular_engine_trigger(&engine, 160, 1);
    granular_engine_render(&engine, output, 1601, &config);
    assert(granular_engine_active_voices(&engine) == 0);

    free(output);
    free(sample);
}

static EffectsConfig default_effects_config(void)
{
    EffectsConfig config = {
        .wet_percent = 0,
        .feedback_tenths_percent = 900,
        .size_percent = 100,
        .damping_percent = 10,
        .freeze = false,
        .highpass_hz = 0,
        .lowpass_hz = 8000,
    };
    return config;
}

static int64_t signal_energy(const int16_t *samples, int frames)
{
    int64_t total = 0;
    for (int i = 0; i < frames * 2; ++i)
        total += labs(samples[i]);
    return total;
}

static void test_effects(void)
{
    enum { RATE = 32000, FRAMES = 32768 };
    int32_t *input = calloc(FRAMES * 2, sizeof(*input));
    int16_t *output = calloc(FRAMES * 2, sizeof(*output));
    assert(input != NULL && output != NULL);
    EffectsState state;
    assert(effects_init(&state, RATE));
    EffectsConfig config = default_effects_config();

    input[0] = 12000;
    input[1] = -8000;
    effects_process(&state, input, output, 128, &config);
    assert(output[0] == 12000);
    assert(output[1] == -8000);

    effects_reset(&state);
    memset(input, 0, FRAMES * 2 * sizeof(*input));
    memset(output, 0, FRAMES * 2 * sizeof(*output));
    input[0] = 24000;
    input[1] = 12000;
    config.wet_percent = 100;
    effects_process(&state, input, output, FRAMES, &config);
    assert(signal_energy(output + 4096 * 2, FRAMES - 4096) > 100000);

    effects_reset(&state);
    for (int i = 0; i < FRAMES; ++i) {
        input[i * 2] = (i & 1) ? 16000 : -16000;
        input[i * 2 + 1] = input[i * 2];
    }
    config.wet_percent = 0;
    config.lowpass_hz = 500;
    effects_process(&state, input, output, FRAMES, &config);
    int64_t filtered = signal_energy(output, FRAMES);
    int64_t unfiltered = (int64_t)16000 * FRAMES * 2;
    assert(filtered < unfiltered / 4);

    effects_close(&state);
    free(output);
    free(input);
}

static void test_freeze_blocks_new_input(void)
{
    enum { RATE = 32000, PRIME_FRAMES = 8192, FROZEN_FRAMES = 4096 };
    int32_t *prime = calloc(PRIME_FRAMES * 2, sizeof(*prime));
    int32_t *silence = calloc(FROZEN_FRAMES * 2, sizeof(*silence));
    int32_t *intrusion = calloc(FROZEN_FRAMES * 2, sizeof(*intrusion));
    int16_t *discard_a = calloc(PRIME_FRAMES * 2, sizeof(*discard_a));
    int16_t *discard_b = calloc(PRIME_FRAMES * 2, sizeof(*discard_b));
    int16_t *frozen_a = calloc(FROZEN_FRAMES * 2, sizeof(*frozen_a));
    int16_t *frozen_b = calloc(FROZEN_FRAMES * 2, sizeof(*frozen_b));
    assert(prime != NULL && silence != NULL && intrusion != NULL);
    assert(discard_a != NULL && discard_b != NULL);
    assert(frozen_a != NULL && frozen_b != NULL);
    prime[0] = 20000;
    prime[1] = -12000;
    for (int frame = 0; frame < FROZEN_FRAMES; ++frame) {
        intrusion[frame * 2] = (frame & 1) ? 24000 : -24000;
        intrusion[frame * 2 + 1] = -intrusion[frame * 2];
    }

    EffectsState first;
    EffectsState second;
    assert(effects_init(&first, RATE));
    assert(effects_init(&second, RATE));
    EffectsConfig config = default_effects_config();
    config.wet_percent = 100;
    effects_process(&first, prime, discard_a, PRIME_FRAMES, &config);
    effects_process(&second, prime, discard_b, PRIME_FRAMES, &config);
    config.freeze = true;
    effects_process(&first, silence, frozen_a, FROZEN_FRAMES, &config);
    effects_process(&second, intrusion, frozen_b, FROZEN_FRAMES, &config);
    assert(memcmp(frozen_a, frozen_b,
                  FROZEN_FRAMES * 2 * sizeof(*frozen_a)) == 0);
    assert(signal_energy(frozen_a, FROZEN_FRAMES) > 1000);

    effects_close(&second);
    effects_close(&first);
    free(frozen_b);
    free(frozen_a);
    free(discard_b);
    free(discard_a);
    free(intrusion);
    free(silence);
    free(prime);
}

static void test_sample_bank(const char *path)
{
    static const uint8_t check[] = "123456789";
    assert(sample_bank_crc32(check, 9) == UINT32_C(0xCBF43926));

    SampleBank bank;
    assert(sample_bank_open(&bank, path));
    assert(bank.sample_count >= 1 && bank.sample_count <= 64);
    assert(bank.sample_rate == 32000);
    uint32_t largest = sample_bank_largest_sample_count(&bank);
    assert(largest >= 2);
    LoadedSample reusable = {
        .samples = malloc((size_t)largest * sizeof(*reusable.samples)),
        .capacity = largest,
    };
    assert(reusable.samples != NULL);
    uint32_t first_crc = bank.entries[0].crc32;
    bank.entries[0].crc32 ^= UINT32_C(1);
    assert(!sample_bank_load_into(&bank, 0, &reusable));
    bank.entries[0].crc32 = first_crc;
    for (uint32_t index = 0; index < bank.sample_count; ++index) {
        LoadedSample sample;
        assert(sample_bank_load(&bank, index, &sample));
        assert(sample.samples != NULL);
        assert(sample.sample_count >= 2);
        assert(sample.name[0] != '\0');
        loaded_sample_free(&sample);
        assert(sample_bank_load_into(&bank, index, &reusable));
        assert(reusable.sample_count <= reusable.capacity);
    }
    loaded_sample_free(&reusable);
    sample_bank_close(&bank);
}

int main(int argc, char **argv)
{
    assert(argc == 2);
    test_parameters();
    test_random_startup();
    test_timing_and_position();
    test_granular_engine();
    test_gate_burst_spacing();
    test_pitch_changes_grain_duration();
    test_effects();
    test_freeze_blocks_new_input();
    test_sample_bank(argv[1]);
    puts("host tests: all checks passed");
    return 0;
}
