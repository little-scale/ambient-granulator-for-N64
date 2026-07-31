#ifndef AMBIENT_N64_UI_H
#define AMBIENT_N64_UI_H

#include <libdragon.h>

#include "granular_engine.h"
#include "parameters.h"
#include "sample_bank.h"

#define UI_MARKER_COUNT 32

typedef enum {
    UI_VIEW_CONTROL,
    UI_VIEW_WAVEFORM,
    UI_VIEW_BROWSER
} UiView;

typedef struct {
    UiView view;
    UiView return_view;
    ParameterId selected_parameter;
    int playhead_x;
    int sample_index;
    int browser_index;
    int live_pitch;
    int live_pan;
    int marker_x[UI_MARKER_COUNT];
    int marker_ttl[UI_MARKER_COUNT];
    int next_marker;
    bool b_used;
} UiState;

typedef struct {
    const ParameterState *parameters;
    const LoadedSample *sample;
    const SampleBank *bank;
    const UiState *ui;
    uint16_t peak_left;
    uint16_t peak_right;
    uint16_t held_peak_left;
    uint16_t held_peak_right;
    uint32_t grains_launched;
    int active_voices;
    int sample_rate;
    int render_load_percent;
    int worst_render_load_percent;
    uint32_t audio_faults;
    bool controller_connected;
    bool kiosk_mode;
    const char *status;
} UiSnapshot;

void ui_state_init(UiState *state);
void ui_add_marker(UiState *state, int x);
void ui_tick_markers(UiState *state);
void ui_render(surface_t *surface, const UiSnapshot *snapshot);

#endif
