#include "granular_engine.h"

#include <math.h>
#include <string.h>

static int clamp_int(int value, int minimum, int maximum)
{
    if (value < minimum)
        return minimum;
    if (value > maximum)
        return maximum;
    return value;
}

static int16_t clamp_s16(int32_t value)
{
    if (value > 32767)
        return 32767;
    if (value < -32768)
        return -32768;
    return (int16_t)value;
}

static uint32_t random_next(GranularEngine *engine)
{
    uint32_t x = engine->random_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    engine->random_state = x;
    return x;
}

static int random_signed(GranularEngine *engine, int amount)
{
    if (amount <= 0)
        return 0;
    uint32_t span = (uint32_t)(amount * 2 + 1);
    return (int)(random_next(engine) % span) - amount;
}

int granular_interval_frames(int output_rate, bool synchronized, int bpm,
                             int denominator, int interval_ms)
{
    int64_t frames;
    if (output_rate <= 0)
        return 1;
    if (synchronized) {
        if (bpm < 1)
            bpm = 1;
        if (denominator < 1)
            denominator = 1;
        frames = (int64_t)output_rate * 60 * 4;
        frames = (frames + (int64_t)bpm * denominator / 2)
               / ((int64_t)bpm * denominator);
    } else {
        if (interval_ms < 1)
            interval_ms = 1;
        frames = ((int64_t)output_rate * interval_ms + 500) / 1000;
    }
    if (frames < 1)
        frames = 1;
    if (frames > INT32_MAX)
        frames = INT32_MAX;
    return (int)frames;
}

int granular_range_offset(int range, uint32_t random_value)
{
    if (range > 0) {
        uint32_t span = (uint32_t)(range * 2 + 1);
        return (int)(random_value % span) - range;
    }
    if (range < 0)
        return (int)(random_value % (uint32_t)(-range + 1));
    return 0;
}

uint32_t granular_pitch_step_q16(uint32_t source_rate, int output_rate,
                                 int semitones, int cents)
{
    if (source_rate == 0 || output_rate <= 0)
        return 1;
    double pitch = pow(2.0, ((double)semitones * 100.0 + cents) / 1200.0);
    double step = (double)source_rate * pitch * 65536.0 / output_rate;
    if (step < 1.0)
        step = 1.0;
    if (step > UINT32_MAX)
        step = UINT32_MAX;
    return (uint32_t)(step + 0.5);
}

void granular_engine_init(GranularEngine *engine, uint32_t output_rate)
{
    memset(engine, 0, sizeof(*engine));
    engine->output_rate = output_rate;
    engine->random_state = UINT32_C(0x6E363447);
}

void granular_engine_seed(GranularEngine *engine, uint32_t seed)
{
    engine->random_state = seed != 0 ? seed : UINT32_C(0x6E363447);
}

void granular_engine_set_sample(GranularEngine *engine,
                                const int16_t *sample,
                                uint32_t sample_count,
                                uint32_t source_rate)
{
    granular_engine_stop(engine);
    engine->sample = sample;
    engine->sample_count = sample_count;
    engine->source_rate = source_rate;
}

void granular_engine_stop(GranularEngine *engine)
{
    for (int index = 0; index < GRANULAR_VOICE_COUNT; ++index)
        engine->voices[index].active = false;
    engine->burst_remaining = 0;
    engine->frames_until_grain = 0;
    engine->gate_repeat_pending = false;
    engine->previous_gate = false;
}

void granular_engine_trigger(GranularEngine *engine, int center_x,
                             int grain_count)
{
    engine->burst_center = clamp_int(center_x, 0,
                                     GRANULAR_SCREEN_WIDTH - 1);
    engine->burst_remaining = clamp_int(grain_count, 1, 32);
    engine->frames_until_grain = 0;
    engine->gate_repeat_pending = false;
}

static void push_marker(GranularEngine *engine, int x)
{
    uint8_t next = (uint8_t)((engine->marker_write + 1U)
                             % GRANULAR_MARKER_COUNT);
    if (next == engine->marker_read)
        return;
    engine->markers[engine->marker_write] = x;
    engine->marker_write = next;
}

bool granular_engine_pop_marker(GranularEngine *engine, int *x)
{
    if (engine->marker_read == engine->marker_write)
        return false;
    *x = engine->markers[engine->marker_read];
    engine->marker_read = (uint8_t)((engine->marker_read + 1U)
                                    % GRANULAR_MARKER_COUNT);
    return true;
}

static int32_t gain_q15(int gain_db, int volume_percent)
{
    double gain = pow(10.0, gain_db / 20.0);
    gain *= volume_percent / 100.0;
    if (gain > 8.0)
        gain = 8.0;
    return (int32_t)(gain * 32768.0 + 0.5);
}

static void launch_grain(GranularEngine *engine,
                         const GranularConfig *config)
{
    if (engine->sample == NULL || engine->sample_count < 2)
        return;

    int x = engine->burst_center
          + granular_range_offset(config->range, random_next(engine));
    x = clamp_int(x, 0, GRANULAR_SCREEN_WIDTH - 1);
    uint32_t source_index = (uint32_t)(((uint64_t)x
        * (engine->sample_count - 1U)) / (GRANULAR_SCREEN_WIDTH - 1U));

    int semitones = config->pitch_semitones + config->live_pitch
                  + random_signed(engine, config->pitch_deviation);
    int cents = config->fine_cents
              + random_signed(engine, config->fine_deviation_cents);
    int pan = clamp_int(config->pan_percent + config->live_pan
                        + random_signed(engine, config->pan_divergence),
                        -100, 100);
    int32_t base_gain = gain_q15(config->gain_db, config->volume_percent);

    GranularVoice *voice = &engine->voices[engine->next_voice];
    engine->next_voice = (engine->next_voice + 1) % GRANULAR_VOICE_COUNT;
    memset(voice, 0, sizeof(*voice));
    voice->length = (uint32_t)(((uint64_t)config->length_ms
        * engine->source_rate + 500U) / 1000U);
    if (voice->length < 2)
        voice->length = 2;
    if (voice->length > engine->sample_count)
        voice->length = engine->sample_count;
    if (source_index + voice->length > engine->sample_count)
        source_index = engine->sample_count - voice->length;
    source_index &= ~UINT32_C(1);
    voice->source = engine->sample + source_index;
    voice->step_q16 = granular_pitch_step_q16(
        engine->source_rate, (int)engine->output_rate, semitones, cents);
    voice->attack_samples = voice->length
                           * (uint32_t)config->attack_percent / 100U;
    voice->release_samples = voice->length
                            * (uint32_t)config->release_percent / 100U;
    voice->left_gain_q15 = base_gain * (100 - pan) / 200;
    voice->right_gain_q15 = base_gain * (100 + pan) / 200;
    voice->active = true;
    engine->grains_launched++;
    push_marker(engine, x);
}

static int next_interval(GranularEngine *engine,
                         const GranularConfig *config)
{
    static const int divisions[4] = { 8, 16, 32, 64 };
    int division_index = clamp_int(config->division, 0, 3);
    int base = granular_interval_frames(
        (int)engine->output_rate, config->clock_sync, config->bpm,
        divisions[division_index], config->interval_ms);
    int jitter = base * clamp_int(config->jitter_percent, 0, 100) / 100;
    int interval = base + random_signed(engine, jitter);
    return interval < 1 ? 1 : interval;
}

static int32_t render_voice(GranularVoice *voice)
{
    uint32_t source_index = (uint32_t)(voice->position_q16 >> 16);
    if (source_index >= voice->length) {
        voice->active = false;
        return 0;
    }

    uint32_t next_index = source_index + 1U;
    if (next_index >= voice->length)
        next_index = source_index;
    uint32_t fraction = (uint32_t)voice->position_q16 & UINT32_C(0xFFFF);
    int32_t first = voice->source[source_index];
    int32_t second = voice->source[next_index];
    int32_t sample = first + (int32_t)(((int64_t)(second - first)
                                      * fraction) >> 16);
    int32_t envelope = 32767;
    if (voice->attack_samples > 0
            && source_index < voice->attack_samples)
        envelope = (int32_t)((uint64_t)source_index * 32767U
                             / voice->attack_samples);
    uint32_t from_end = voice->length - 1U - source_index;
    if (voice->release_samples > 0
            && from_end < voice->release_samples) {
        int32_t release = (int32_t)((uint64_t)from_end * 32767U
                                   / voice->release_samples);
        if (release < envelope)
            envelope = release;
    }

    voice->position_q16 += voice->step_q16;
    return (sample * envelope) >> 15;
}

void granular_engine_render(GranularEngine *engine,
                            int32_t *interleaved_stereo, size_t frames,
                            const GranularConfig *config)
{
    memset(interleaved_stereo, 0, frames * 2U * sizeof(*interleaved_stereo));

    if (config->gate && !engine->previous_gate)
        granular_engine_trigger(engine, config->center_x,
                                config->grain_count);
    engine->previous_gate = config->gate;

    for (size_t frame = 0; frame < frames; ++frame) {
        if (config->gate)
            engine->burst_center = clamp_int(
                config->center_x, 0, GRANULAR_SCREEN_WIDTH - 1);
        if (engine->gate_repeat_pending && !config->gate) {
            engine->gate_repeat_pending = false;
            engine->frames_until_grain = 0;
        }
        if ((engine->burst_remaining > 0
                || engine->gate_repeat_pending)
                && engine->frames_until_grain > 0)
            engine->frames_until_grain--;
        if ((engine->burst_remaining > 0
                || engine->gate_repeat_pending)
                && engine->frames_until_grain <= 0) {
            if (engine->gate_repeat_pending) {
                engine->gate_repeat_pending = false;
                engine->burst_remaining = clamp_int(
                    config->grain_count, 1, 32);
            }
            launch_grain(engine, config);
            engine->burst_remaining--;
            if (engine->burst_remaining > 0) {
                engine->frames_until_grain = next_interval(engine, config);
            } else if (config->gate) {
                engine->gate_repeat_pending = true;
                engine->frames_until_grain = next_interval(engine, config);
            }
        }

        int64_t left = 0;
        int64_t right = 0;
        for (int index = 0; index < GRANULAR_VOICE_COUNT; ++index) {
            GranularVoice *voice = &engine->voices[index];
            if (!voice->active)
                continue;
            int32_t sample = render_voice(voice);
            left += ((int64_t)sample * voice->left_gain_q15) >> 15;
            right += ((int64_t)sample * voice->right_gain_q15) >> 15;
        }
        interleaved_stereo[frame * 2U] = clamp_s16((int32_t)left);
        interleaved_stereo[frame * 2U + 1U] = clamp_s16((int32_t)right);
        engine->rendered_frames++;
    }
}

int granular_engine_active_voices(const GranularEngine *engine)
{
    int count = 0;
    for (int index = 0; index < GRANULAR_VOICE_COUNT; ++index)
        if (engine->voices[index].active)
            count++;
    return count;
}
