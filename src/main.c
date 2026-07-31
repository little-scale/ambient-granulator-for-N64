#include <libdragon.h>

#include "effects.h"
#include "granular_engine.h"
#include "parameters.h"
#include "sample_bank.h"
#include "startup.h"
#include "ui.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    DIR_UP = 1,
    DIR_DOWN = 2,
    DIR_LEFT = 4,
    DIR_RIGHT = 8
};

typedef struct {
    ParameterState parameters;
    SampleBank bank;
    LoadedSample sample;
    GranularEngine engine;
    EffectsState effects;
    UiState ui;
    surface_t ui_canvas;
    volatile bool ui_copy_busy;
    int32_t *mix_buffer;
    size_t mix_capacity;
    volatile int trigger_requests;
    volatile bool gate;
    volatile bool reset_effects_request;
    volatile int render_load_percent;
    volatile int worst_render_load_percent;
    volatile uint32_t audio_faults;
    volatile bool startup_freeze_pending;
    uint32_t startup_grain_target;
    bool kiosk_mode;
    uint32_t kiosk_seed;
    uint64_t kiosk_deadline_ticks;
    int repeated_direction;
    int direction_frames;
    char status[40];
    int status_ttl;
} Application;

static Application application;

static uint32_t boot_random_seed(void)
{
    /*
     * The libdragon IPL3 leaves its boot-time entropy at SP DMEM + 4.
     * Read it before initializing RSP/RDP services, then mix in the current
     * CPU tick count so warm launches and emulator sessions also diverge.
     */
    volatile const uint32_t *boot_entropy =
        (volatile const uint32_t *)(uintptr_t)UINT32_C(0xA4000004);
    uint64_t ticks = get_ticks();
    return startup_mix_seed(*boot_entropy
                          ^ (uint32_t)ticks
                          ^ (uint32_t)(ticks >> 32));
}

static bool persistent_startup_seed(uint32_t entropy, uint32_t *seed,
                                    int *previous_sample)
{
    uint8_t block[STARTUP_STATE_BLOCK_SIZE];
    uint32_t saved_seed;
    uint8_t saved_sample;

    *seed = entropy;
    *previous_sample = -1;
    if (eeprom_present() == EEPROM_NONE)
        return false;

    eeprom_read(0, block);
    if (startup_state_decode(block, &saved_seed, &saved_sample)) {
        *seed = startup_advance_seed(saved_seed, entropy);
        *previous_sample = (int)saved_sample;
    }
    return true;
}

static void save_startup_state(uint32_t seed, uint32_t sample_index)
{
    uint8_t block[STARTUP_STATE_BLOCK_SIZE];
    startup_state_encode(block, seed, (uint8_t)sample_index);
    eeprom_write(0, block);
}

static void ui_copy_complete(void *opaque)
{
    /*
     * This callback runs only after the RDP has finished reading ui_canvas.
     * Offer the completed framebuffer to VI, then release the private canvas
     * for the CPU to assemble the next frame.
     */
    display_show((surface_t *)opaque);
    application.ui_copy_busy = false;
}

static int clamp_int(int value, int minimum, int maximum)
{
    if (value < minimum)
        return minimum;
    if (value > maximum)
        return maximum;
    return value;
}

static void set_status(const char *message)
{
    snprintf(application.status, sizeof(application.status), "%s", message);
    application.status_ttl = 180;
}

static GranularConfig granular_config_snapshot(void)
{
    const int *value = application.parameters.value;
    GranularConfig config = {
        .center_x = application.ui.playhead_x,
        .range = value[PARAM_RANGE],
        .pitch_semitones = value[PARAM_PITCH],
        .fine_cents = value[PARAM_FINE],
        .pitch_deviation = value[PARAM_PITCH_DEVIATION],
        .fine_deviation_cents = value[PARAM_FINE_DEVIATION],
        .clock_sync = value[PARAM_CLOCK] != 0,
        .bpm = value[PARAM_BPM],
        .division = value[PARAM_DIVISION],
        .interval_ms = value[PARAM_INTERVAL],
        .jitter_percent = value[PARAM_JITTER],
        .grain_count = value[PARAM_GRAINS],
        .length_ms = value[PARAM_LENGTH],
        .attack_percent = value[PARAM_ATTACK],
        .release_percent = value[PARAM_RELEASE],
        .gain_db = value[PARAM_GAIN],
        .volume_percent = value[PARAM_VOLUME],
        .pan_percent = value[PARAM_PAN],
        .pan_divergence = value[PARAM_PAN_DEVIATION],
        .live_pitch = application.ui.live_pitch,
        .live_pan = application.ui.live_pan,
        .gate = application.gate,
    };
    return config;
}

static EffectsConfig effects_config_snapshot(void)
{
    const int *value = application.parameters.value;
    EffectsConfig config = {
        .wet_percent = value[PARAM_REVERB],
        .feedback_tenths_percent = value[PARAM_REVERB_FEEDBACK],
        .size_percent = value[PARAM_REVERB_SIZE],
        .damping_percent = value[PARAM_REVERB_DAMP],
        .freeze = value[PARAM_REVERB_FREEZE] != 0,
        .highpass_hz = value[PARAM_HIGHPASS],
        .lowpass_hz = value[PARAM_LOWPASS],
    };
    return config;
}

static void audio_fill(short *buffer, size_t frames)
{
    uint64_t started = get_ticks();
    if (frames > application.mix_capacity) {
        memset(buffer, 0, frames * 2U * sizeof(*buffer));
        application.audio_faults++;
        return;
    }
    if (application.reset_effects_request) {
        effects_reset(&application.effects);
        application.reset_effects_request = false;
    }

    GranularConfig granular = granular_config_snapshot();
    if (application.trigger_requests > 0) {
        application.trigger_requests--;
        granular_engine_trigger(&application.engine, granular.center_x,
                                granular.grain_count);
    }
    granular_engine_render(&application.engine, application.mix_buffer,
                           frames, &granular);
    EffectsConfig effects = effects_config_snapshot();
    effects_process(&application.effects, application.mix_buffer,
                    buffer, frames, &effects);
    if (application.startup_freeze_pending
            && startup_texture_ready(
                application.engine.grains_launched,
                application.startup_grain_target,
                application.engine.burst_remaining,
                granular_engine_active_voices(&application.engine),
                application.engine.gate_repeat_pending)) {
        application.parameters.value[PARAM_REVERB_FREEZE] = 1;
        application.startup_freeze_pending = false;
    }
    uint64_t elapsed = get_ticks() - started;
    uint64_t deadline = (uint64_t)frames * (uint64_t)TICKS_PER_SECOND
                      / application.engine.output_rate;
    int load = deadline > 0 ? (int)(elapsed * 100U / deadline) : 999;
    load = clamp_int(load, 0, 999);
    application.render_load_percent = load;
    if (load > application.worst_render_load_percent)
        application.worst_render_load_percent = load;
}

static bool load_sample(int index)
{
    if (index < 0 || (uint32_t)index >= application.bank.sample_count)
        return false;

    application.startup_freeze_pending = false;
    audio_pause(true);
    if (!sample_bank_load_into(&application.bank, (uint32_t)index,
                               &application.sample)) {
        audio_pause(false);
        set_status("SAMPLE LOAD FAILED");
        return false;
    }
    application.ui.sample_index = index;
    application.ui.playhead_x = 160;
    granular_engine_set_sample(&application.engine,
                               application.sample.samples,
                               application.sample.sample_count,
                               application.sample.sample_rate);
    audio_pause(false);
    set_status("SAMPLE LOADED");
    application.trigger_requests++;
    return true;
}

static void schedule_kiosk_deadline(uint64_t now, uint32_t seconds)
{
    application.kiosk_deadline_ticks = now
        + (uint64_t)seconds * (uint64_t)TICKS_PER_SECOND;
}

static bool load_kiosk_texture(const KioskPlan *plan)
{
    int index = (int)plan->sample_index;
    if (index < 0 || (uint32_t)index >= application.bank.sample_count)
        return false;

    /*
     * Kiosk transitions are serviced only after the burst is complete and
     * Freeze is active.  With no grain voices reading the sample buffer, the
     * next entry can stream into that reusable buffer while the AI callback
     * keeps circulating the frozen reverb.  Only the final pointer/config
     * handoff needs a short interrupt guard.
     */
    if (!sample_bank_load_into(&application.bank, (uint32_t)index,
                               &application.sample)) {
        set_status("KIOSK SAMPLE LOAD FAILED");
        return false;
    }

    disable_interrupts();
    application.parameters.value[PARAM_REVERB_FREEZE] = 0;
    application.ui.sample_index = index;
    application.ui.browser_index = index;
    application.ui.playhead_x = (int)plan->playhead_x;
    application.parameters.value[PARAM_PITCH] = plan->pitch_semitones;
    application.ui.live_pitch = 0;
    application.ui.live_pan = 0;
    granular_engine_set_sample(&application.engine,
                               application.sample.samples,
                               application.sample.sample_count,
                               application.sample.sample_rate);
    granular_engine_seed(
        &application.engine,
        startup_mix_seed(application.kiosk_seed ^ UINT32_C(0x47524149)));
    int grains = application.parameters.value[PARAM_GRAINS];
    granular_engine_trigger(&application.engine,
                            application.ui.playhead_x, grains);
    application.startup_grain_target =
        application.engine.grains_launched + (uint32_t)grains;
    application.startup_freeze_pending = true;
    enable_interrupts();
    set_status("KIOSK NEW TEXTURE");
    return true;
}

static void service_kiosk(void)
{
    if (!application.kiosk_mode)
        return;
    uint64_t now = get_ticks();
    if (now < application.kiosk_deadline_ticks)
        return;
    if (application.startup_freeze_pending
            || application.parameters.value[PARAM_REVERB_FREEZE] == 0
            || application.engine.burst_remaining > 0
            || application.engine.gate_repeat_pending
            || granular_engine_active_voices(&application.engine) > 0) {
        return;
    }

    uint32_t entropy = (uint32_t)now ^ (uint32_t)(now >> 32);
    application.kiosk_seed = startup_advance_seed(
        application.kiosk_seed, entropy);
    KioskPlan plan;
    kiosk_plan(application.kiosk_seed, application.bank.sample_count,
               application.ui.sample_index, 320, &plan);
    load_kiosk_texture(&plan);
    schedule_kiosk_deadline(now, plan.interval_seconds);
}

static int digital_directions(joypad_inputs_t input)
{
    int result = 0;
    if (input.btn.d_up)
        result |= DIR_UP;
    if (input.btn.d_down)
        result |= DIR_DOWN;
    if (input.btn.d_left)
        result |= DIR_LEFT;
    if (input.btn.d_right)
        result |= DIR_RIGHT;
    return result;
}

static int repeated_directions(joypad_inputs_t input)
{
    int current = digital_directions(input);
    if (current == 0) {
        application.repeated_direction = 0;
        application.direction_frames = 0;
        return 0;
    }
    if (current != application.repeated_direction) {
        application.repeated_direction = current;
        application.direction_frames = 0;
        return current;
    }
    application.direction_frames++;
    if (application.direction_frames == 15)
        return current;
    if (application.direction_frames > 15) {
        int period = application.direction_frames >= 60 ? 1 : 3;
        if ((application.direction_frames - 15) % period == 0)
            return current;
    }
    return 0;
}

static void edit_selected(int directions)
{
    ParameterId id = application.ui.selected_parameter;
    const ParameterDefinition *definition = &parameter_definitions[id];
    if (directions & DIR_LEFT)
        parameters_nudge(&application.parameters, id, -definition->step);
    if (directions & DIR_RIGHT)
        parameters_nudge(&application.parameters, id, definition->step);
    if (directions & DIR_DOWN)
        parameters_nudge(&application.parameters, id,
                         -definition->coarse_step);
    if (directions & DIR_UP)
        parameters_nudge(&application.parameters, id,
                         definition->coarse_step);
    if (directions != 0)
        application.ui.b_used = true;
}

static void navigate_parameters(int directions)
{
    int horizontal = (directions & DIR_RIGHT ? 1 : 0)
                   - (directions & DIR_LEFT ? 1 : 0);
    int vertical = (directions & DIR_DOWN ? 1 : 0)
                 - (directions & DIR_UP ? 1 : 0);
    application.ui.selected_parameter = parameters_move(
        application.ui.selected_parameter, horizontal, vertical);
}

static void reset_instrument(void)
{
    application.startup_freeze_pending = false;
    parameters_reset(&application.parameters);
    application.ui.playhead_x = 160;
    application.ui.live_pan = 0;
    application.ui.live_pitch = 0;
    application.reset_effects_request = true;
    set_status("FACTORY PRESET");
    application.trigger_requests++;
}

static void handle_browser(joypad_buttons_t pressed, int directions)
{
    if (pressed.z) {
        application.ui.view = application.ui.return_view;
        return;
    }
    if ((directions & DIR_UP) && application.ui.browser_index > 0)
        application.ui.browser_index--;
    if ((directions & DIR_DOWN)
            && (uint32_t)(application.ui.browser_index + 1)
               < application.bank.sample_count)
        application.ui.browser_index++;
    if (directions & DIR_LEFT)
        application.ui.browser_index = clamp_int(
            application.ui.browser_index - 10, 0,
            (int)application.bank.sample_count - 1);
    if (directions & DIR_RIGHT)
        application.ui.browser_index = clamp_int(
            application.ui.browser_index + 10, 0,
            (int)application.bank.sample_count - 1);
    if (pressed.a || pressed.b) {
        int selected = application.ui.browser_index;
        if (load_sample(selected))
            application.ui.view = application.ui.return_view;
    }
}

static void handle_input(void)
{
    joypad_poll();
    joypad_inputs_t input = joypad_get_inputs(JOYPAD_PORT_1);
    joypad_buttons_t pressed = joypad_get_buttons_pressed(JOYPAD_PORT_1);
    joypad_buttons_t released = joypad_get_buttons_released(JOYPAD_PORT_1);
    int directions = repeated_directions(input);

    if (application.kiosk_mode
            && kiosk_controller_activity(
                input.btn.raw, input.stick_x, input.stick_y,
                input.cstick_x, input.cstick_y,
                input.analog_l, input.analog_r)) {
        application.kiosk_mode = false;
        application.startup_freeze_pending = false;
        set_status("KIOSK MODE OFF");
    }

    if (application.ui.view == UI_VIEW_BROWSER) {
        application.gate = false;
        handle_browser(pressed, directions);
        return;
    }

    if (pressed.start && input.btn.z) {
        reset_instrument();
    } else if (pressed.start) {
        application.ui.view = application.ui.view == UI_VIEW_CONTROL
            ? UI_VIEW_WAVEFORM : UI_VIEW_CONTROL;
    }
    if (pressed.z && !pressed.start) {
        application.ui.return_view = application.ui.view;
        application.ui.view = UI_VIEW_BROWSER;
        application.ui.browser_index = application.ui.sample_index;
        application.gate = false;
        return;
    }
    if (pressed.l) {
        application.startup_freeze_pending = false;
        application.parameters.value[PARAM_REVERB_FREEZE] ^= 1;
    }
    if (pressed.r)
        application.parameters.value[PARAM_CLOCK] ^= 1;

    if (pressed.b)
        application.ui.b_used = false;
    if (input.btn.b && directions != 0) {
        edit_selected(directions);
    } else if (directions != 0) {
        if (application.ui.view == UI_VIEW_CONTROL) {
            navigate_parameters(directions);
        } else {
            if (directions & DIR_LEFT)
                application.ui.playhead_x--;
            if (directions & DIR_RIGHT)
                application.ui.playhead_x++;
            application.ui.playhead_x = clamp_int(
                application.ui.playhead_x, 0, 319);
        }
    }
    if (released.b && !application.ui.b_used)
        application.trigger_requests++;

    application.gate = input.btn.a;
    int stick_x = input.stick_x;
    int stick_y = input.stick_y;
    if (stick_x > -12 && stick_x < 12)
        stick_x = 0;
    if (stick_y > -12 && stick_y < 12)
        stick_y = 0;
    application.ui.live_pan = clamp_int(stick_x * 100 / 85, -100, 100);
    application.ui.live_pitch = clamp_int(stick_y * 12 / 85, -12, 12);

    if (input.btn.c_left)
        application.ui.playhead_x -= 2;
    if (input.btn.c_right)
        application.ui.playhead_x += 2;
    application.ui.playhead_x = clamp_int(application.ui.playhead_x, 0, 319);
    if (input.btn.c_down)
        parameters_nudge(&application.parameters, PARAM_RANGE, -1);
    if (input.btn.c_up)
        parameters_nudge(&application.parameters, PARAM_RANGE, 1);
}

static bool initialize(void)
{
    memset(&application, 0, sizeof(application));
    parameters_reset(&application.parameters);
    ui_state_init(&application.ui);
    uint32_t startup_seed = boot_random_seed();
    debug_init_emulog();
    dfs_init(DFS_DEFAULT_LOCATION);
    joypad_init();
    int previous_sample;
    bool startup_save_available = persistent_startup_seed(
        startup_seed, &startup_seed, &previous_sample);
    application.parameters.value[PARAM_PITCH] =
        startup_pitch_semitones(startup_seed);
    application.kiosk_seed = startup_mix_seed(
        startup_seed ^ UINT32_C(0x4B494F53));
    application.kiosk_mode = true;

    if (!sample_bank_open(&application.bank, "rom://sample_bank.bin"))
        return false;
    uint32_t startup_sample = startup_sample_index_avoiding(
        startup_seed, application.bank.sample_count, previous_sample);
    if (startup_save_available)
        save_startup_state(startup_seed, startup_sample);
    application.ui.sample_index = (int)startup_sample;
    application.ui.browser_index = (int)startup_sample;
    application.ui.playhead_x = (int)startup_playhead_x(startup_seed, 320);
    application.sample.capacity = sample_bank_largest_sample_count(
        &application.bank);
    application.sample.samples = malloc(
        (size_t)application.sample.capacity
        * sizeof(*application.sample.samples));
    if (application.sample.samples == NULL
            || !sample_bank_load_into(&application.bank, startup_sample,
                                      &application.sample))
        return false;

    audio_init(32000, 4);
    int sample_rate = audio_get_frequency();
    int buffer_frames = audio_get_buffer_length();
    if (sample_rate <= 0 || buffer_frames <= 0)
        return false;
    application.mix_capacity = (size_t)buffer_frames;
    application.mix_buffer = malloc((size_t)buffer_frames * 2U
                                    * sizeof(*application.mix_buffer));
    if (application.mix_buffer == NULL)
        return false;
    granular_engine_init(&application.engine, (uint32_t)sample_rate);
    granular_engine_seed(
        &application.engine,
        startup_mix_seed(startup_seed ^ UINT32_C(0x47524149)));
    granular_engine_set_sample(&application.engine,
                               application.sample.samples,
                               application.sample.sample_count,
                               application.sample.sample_rate);
    if (!effects_init(&application.effects, sample_rate))
        return false;
    int startup_grains = application.parameters.value[PARAM_GRAINS];
    granular_engine_trigger(&application.engine,
                            application.ui.playhead_x, startup_grains);
    application.startup_grain_target =
        application.engine.grains_launched + (uint32_t)startup_grains;
    application.startup_freeze_pending = true;
    audio_set_buffer_callback(audio_fill);
    /*
     * Registering the pull callback does not enqueue the first AI DMA.
     * Prime the queue once so subsequent buffer-complete interrupts keep
     * invoking audio_fill().
     */
    audio_write_silence();

    display_init(RESOLUTION_320x240, DEPTH_32_BPP, 3,
                 GAMMA_NONE, FILTERS_DISABLED);
    rdpq_init();
    application.ui_canvas = surface_alloc(FMT_RGBA32, 320, 240);
    if (application.ui_canvas.buffer == NULL)
        return false;
    schedule_kiosk_deadline(
        get_ticks(), kiosk_interval_seconds(application.kiosk_seed));
    set_status("KIOSK MODE");
    return true;
}

int main(void)
{
    if (!initialize()) {
        console_init();
        printf("Ambient Granulator N64\n\nInitialization failed.\n");
        printf("Bank: %s\n", application.bank.error);
        while (1) {
        }
    }

    while (1) {
        handle_input();
        service_kiosk();
        int marker;
        while (granular_engine_pop_marker(&application.engine, &marker))
            ui_add_marker(&application.ui, marker);
        ui_tick_markers(&application.ui);
        if (application.status_ttl > 0)
            application.status_ttl--;
        else
            application.status[0] = '\0';

        UiSnapshot snapshot = {
            .parameters = &application.parameters,
            .sample = &application.sample,
            .bank = &application.bank,
            .ui = &application.ui,
            .peak_left = application.effects.peak_left,
            .peak_right = application.effects.peak_right,
            .held_peak_left = application.effects.held_peak_left,
            .held_peak_right = application.effects.held_peak_right,
            .grains_launched = application.engine.grains_launched,
            .active_voices = granular_engine_active_voices(
                &application.engine),
            .sample_rate = audio_get_frequency(),
            .render_load_percent = application.render_load_percent,
            .worst_render_load_percent =
                application.worst_render_load_percent,
            .audio_faults = application.audio_faults,
            .controller_connected = joypad_is_connected(JOYPAD_PORT_1),
            .kiosk_mode = application.kiosk_mode,
            .status = application.status,
        };
        /*
         * Keep CPU drawing completely separate from the VI framebuffers.
         * Ares' accelerated N64 scanout can otherwise observe uncached CPU
         * framebuffer writes while a frame is being assembled.  Do not touch
         * the private canvas until the preceding asynchronous RDP copy has
         * completed; the completion callback then offers its target to VI.
         */
        while (application.ui_copy_busy) {
        }
        ui_render(&application.ui_canvas, &snapshot);
        surface_t *surface = display_get();
        application.ui_copy_busy = true;
        rdpq_attach(surface, NULL);
        rdpq_set_mode_standard();
        rdpq_mode_filter(FILTER_POINT);
        rdpq_mode_combiner(RDPQ_COMBINER_TEX);
        rdpq_tex_blit(&application.ui_canvas, 0, 0, NULL);
        rdpq_detach_cb(ui_copy_complete, surface);
    }
}
