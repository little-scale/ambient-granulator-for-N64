#include "ui.h"

#include <stdio.h>
#include <string.h>

#define CELL_WIDTH 8
#define CELL_HEIGHT 8
#define SCREEN_WIDTH 320
#define SCREEN_HEIGHT 240
#define WAVEFORM_TOP 28
#define WAVEFORM_BOTTOM 205

static const uint8_t digit_font[12][7] = {
    { 14, 17, 19, 21, 25, 17, 14 },
    {  4, 12,  4,  4,  4,  4, 14 },
    { 14, 17,  1,  2,  4,  8, 31 },
    { 30,  1,  1, 14,  1,  1, 30 },
    {  2,  6, 10, 18, 31,  2,  2 },
    { 31, 16, 16, 30,  1,  1, 30 },
    { 14, 16, 16, 30, 17, 17, 14 },
    { 31,  1,  2,  4,  8,  8,  8 },
    { 14, 17, 17, 14, 17, 17, 14 },
    { 14, 17, 17, 15,  1,  1, 14 },
    {  0,  4,  4, 31,  4,  4,  0 },
    {  0,  0,  0, 31,  0,  0,  0 },
};

static const uint8_t alphabet_font[26][7] = {
    { 14, 17, 17, 31, 17, 17, 17 }, { 30, 17, 17, 30, 17, 17, 30 },
    { 14, 17, 16, 16, 16, 17, 14 }, { 30, 17, 17, 17, 17, 17, 30 },
    { 31, 16, 16, 30, 16, 16, 31 }, { 31, 16, 16, 30, 16, 16, 16 },
    { 14, 17, 16, 23, 17, 17, 15 }, { 17, 17, 17, 31, 17, 17, 17 },
    { 14,  4,  4,  4,  4,  4, 14 }, {  7,  2,  2,  2, 18, 18, 12 },
    { 17, 18, 20, 24, 20, 18, 17 }, { 16, 16, 16, 16, 16, 16, 31 },
    { 17, 27, 21, 21, 17, 17, 17 }, { 17, 25, 21, 19, 17, 17, 17 },
    { 14, 17, 17, 17, 17, 17, 14 }, { 30, 17, 17, 30, 16, 16, 16 },
    { 14, 17, 17, 17, 21, 18, 13 }, { 30, 17, 17, 30, 20, 18, 17 },
    { 15, 16, 16, 14,  1,  1, 30 }, { 31,  4,  4,  4,  4,  4,  4 },
    { 17, 17, 17, 17, 17, 17, 14 }, { 17, 17, 17, 17, 10, 10,  4 },
    { 17, 17, 17, 21, 21, 21, 10 }, { 17, 17, 10,  4, 10, 17, 17 },
    { 17, 17, 10,  4,  4,  4,  4 }, { 31,  1,  2,  4,  8, 16, 31 },
};

static const uint8_t slash_glyph[7] = { 1, 2, 2, 4, 8, 8, 16 };
static const uint8_t percent_glyph[7] = { 17, 2, 4, 8, 16, 17, 0 };
static const uint8_t dot_glyph[7] = { 0, 0, 0, 0, 0, 12, 12 };
static const uint8_t colon_glyph[7] = { 0, 12, 12, 0, 12, 12, 0 };

static uint32_t white(void)
{
    return graphics_make_color(255, 255, 255, 255);
}

static uint32_t black(void)
{
    return graphics_make_color(0, 0, 0, 255);
}

static const uint8_t *glyph_for(char character)
{
    if (character >= '0' && character <= '9')
        return digit_font[character - '0'];
    if (character >= 'A' && character <= 'Z')
        return alphabet_font[character - 'A'];
    if (character >= 'a' && character <= 'z')
        return alphabet_font[character - 'a'];
    if (character == '+')
        return digit_font[10];
    if (character == '-')
        return digit_font[11];
    if (character == '/')
        return slash_glyph;
    if (character == '%')
        return percent_glyph;
    if (character == '.')
        return dot_glyph;
    if (character == ':')
        return colon_glyph;
    return NULL;
}

static void draw_glyph(surface_t *surface, int x, int y, char character,
                       uint32_t color)
{
    const uint8_t *glyph = glyph_for(character);
    if (glyph == NULL)
        return;
    for (int row = 0; row < 7; ++row)
        for (int column = 0; column < 5; ++column)
            if (glyph[row] & (1U << (4 - column)))
                graphics_draw_pixel(surface, x + column, y + row, color);
}

static void draw_text(surface_t *surface, int column, int row,
                      const char *text, bool inverse)
{
    int length = (int)strlen(text);
    int x = column * CELL_WIDTH;
    int y = row * CELL_HEIGHT;
    int visible_length = (SCREEN_WIDTH - x) / CELL_WIDTH;
    if (visible_length < 0)
        visible_length = 0;
    if (length > visible_length)
        length = visible_length;
    if (inverse)
        graphics_draw_box(surface, x, y, length * CELL_WIDTH,
                          CELL_HEIGHT, black());
    uint32_t ink = inverse ? white() : black();
    for (int index = 0; index < length; ++index)
        draw_glyph(surface, x + index * CELL_WIDTH + 1, y,
                   text[index], ink);
}

static void draw_light_text(surface_t *surface, int column, int row,
                            const char *text)
{
    uint32_t ink = white();
    int x = column * CELL_WIDTH;
    int y = row * CELL_HEIGHT;
    int length = (int)strlen(text);
    int visible_length = (SCREEN_WIDTH - x) / CELL_WIDTH;
    if (visible_length < 0)
        visible_length = 0;
    if (length > visible_length)
        length = visible_length;
    for (int index = 0; index < length; ++index)
        draw_glyph(surface, x + index * CELL_WIDTH + 1, y,
                   text[index], ink);
}

static void draw_section(surface_t *surface, int column, int row,
                         const char *name)
{
    draw_text(surface, column, row, name, false);
    int start = (column + (int)strlen(name) + 1) * CELL_WIDTH;
    int end = (column + 18) * CELL_WIDTH;
    if (end > start)
        graphics_draw_line(surface, start, row * CELL_HEIGHT + 6,
                           end, row * CELL_HEIGHT + 6, black());
}

void ui_state_init(UiState *state)
{
    memset(state, 0, sizeof(*state));
    state->view = UI_VIEW_WAVEFORM;
    state->return_view = UI_VIEW_WAVEFORM;
    state->selected_parameter = PARAM_RANGE;
    state->playhead_x = SCREEN_WIDTH / 2;
}

void ui_add_marker(UiState *state, int x)
{
    state->marker_x[state->next_marker] = x;
    state->marker_ttl[state->next_marker] = 18;
    state->next_marker = (state->next_marker + 1) % UI_MARKER_COUNT;
}

void ui_tick_markers(UiState *state)
{
    for (int index = 0; index < UI_MARKER_COUNT; ++index)
        if (state->marker_ttl[index] > 0)
            state->marker_ttl[index]--;
}

static void draw_parameter(surface_t *surface, const UiSnapshot *snapshot,
                           ParameterId id)
{
    const ParameterDefinition *definition = &parameter_definitions[id];
    int label_column = definition->column ? 21 : 1;
    int value_column = definition->column ? 31 : 10;
    char value[16];
    parameters_format(snapshot->parameters, id, value, sizeof(value));
    draw_text(surface, label_column, definition->row,
              definition->name, false);
    draw_text(surface, value_column, definition->row, value,
              id == snapshot->ui->selected_parameter);
}

static void draw_meter(surface_t *surface, int y, uint16_t level,
                       const char *label)
{
    draw_text(surface, 1, y / CELL_HEIGHT, label, false);
    int width = (int)((uint32_t)level * 272U / 32767U);
    graphics_draw_box(surface, 32, y + 1, 272, 5, black());
    if (width < 272)
        graphics_draw_box(surface, 32 + width, y + 1, 272 - width,
                          5, white());
}

static void render_control(surface_t *surface, const UiSnapshot *snapshot)
{
    graphics_fill_screen(surface, white());
    draw_section(surface, 1, 0, "POSITION");
    draw_section(surface, 1, 6, "TIMING");
    draw_section(surface, 1, 12, "GRAIN");
    draw_section(surface, 21, 0, "VOICE");
    draw_section(surface, 21, 8, "SPACE");
    for (int id = 0; id < PARAM_COUNT; ++id)
        draw_parameter(surface, snapshot, (ParameterId)id);

    char line[48];
    snprintf(line, sizeof(line), "S%02d %-20.20s",
             snapshot->ui->sample_index + 1, snapshot->sample->name);
    draw_text(surface, 1, 17, line, false);
    snprintf(line, sizeof(line), "GRAIN %lu  VOICE %d/%d  %dHZ",
             (unsigned long)snapshot->grains_launched,
             snapshot->active_voices, GRANULAR_VOICE_COUNT,
             snapshot->sample_rate);
    draw_text(surface, 1, 18, line, false);
    snprintf(line, sizeof(line), "LIVE P%+02d PN%+03d  %s",
             snapshot->ui->live_pitch, snapshot->ui->live_pan,
             snapshot->controller_connected ? "PAD OK" : "NO PAD");
    draw_text(surface, 1, 19, line, false);
    snprintf(line, sizeof(line), "DSP %03d%% MAX %03d%%  ERR %lu",
             snapshot->render_load_percent,
             snapshot->worst_render_load_percent,
             (unsigned long)snapshot->audio_faults);
    draw_text(surface, 1, 20, line, false);
    draw_meter(surface, 168, snapshot->peak_left, "L");
    draw_meter(surface, 176, snapshot->peak_right, "R");
    snprintf(line, sizeof(line), "PK L%05u R%05u  START WAVE  Z BANK",
             snapshot->held_peak_left, snapshot->held_peak_right);
    draw_text(surface, 1, 23, line, false);
    if (snapshot->status != NULL && snapshot->status[0] != '\0')
        draw_text(surface, 1, 28, snapshot->status, false);
}

static int waveform_y(int16_t value)
{
    return 116 - (int)value * 88 / 32768;
}

static void render_waveform(surface_t *surface, const UiSnapshot *snapshot)
{
    graphics_fill_screen(surface, black());
    char line[48];
    snprintf(line, sizeof(line), "WAVEFORM  S%02d %-24.24s",
             snapshot->ui->sample_index + 1, snapshot->sample->name);
    draw_light_text(surface, 1, 1, line);

    for (int x = 0; x < SCREEN_WIDTH; ++x) {
        int top = waveform_y(snapshot->sample->waveform_max[x]);
        int bottom = waveform_y(snapshot->sample->waveform_min[x]);
        if (top > bottom) {
            int swap = top;
            top = bottom;
            bottom = swap;
        }
        graphics_draw_line(surface, x, top, x, bottom, white());
    }

    int range = snapshot->parameters->value[PARAM_RANGE];
    int left = snapshot->ui->playhead_x;
    int right = snapshot->ui->playhead_x;
    if (range > 0) {
        left -= range;
        right += range;
    } else if (range < 0) {
        right -= range;
    }
    if (left >= 0 && left < SCREEN_WIDTH)
        for (int y = 20; y < 210; y += 6)
            graphics_draw_line(surface, left, y, left, y + 2, white());
    if (right >= 0 && right < SCREEN_WIDTH && right != left)
        for (int y = 20; y < 210; y += 6)
            graphics_draw_line(surface, right, y, right, y + 2, white());
    graphics_draw_line(surface, snapshot->ui->playhead_x, 18,
                       snapshot->ui->playhead_x, 211, white());

    for (int index = 0; index < UI_MARKER_COUNT; ++index) {
        if (snapshot->ui->marker_ttl[index] <= 0)
            continue;
        int x = snapshot->ui->marker_x[index];
        if (x >= 0 && x < SCREEN_WIDTH) {
            int marker_left = x > 0 ? x - 1 : 0;
            int width = (x == 0 || x == SCREEN_WIDTH - 1) ? 2 : 3;
            graphics_draw_box(surface, marker_left, WAVEFORM_TOP, width,
                              WAVEFORM_BOTTOM - WAVEFORM_TOP, black());
        }
    }
    snprintf(line, sizeof(line),
             "POS %03d  RANGE %+04d  P%+03d F%+04d  %s",
             snapshot->ui->playhead_x, range,
             snapshot->parameters->value[PARAM_PITCH]
                 + snapshot->ui->live_pitch,
             snapshot->parameters->value[PARAM_FINE],
             snapshot->parameters->value[PARAM_REVERB_FREEZE]
                 ? "FREEZE" : "LIVE");
    draw_light_text(surface, 1, 27, line);
    if (snapshot->kiosk_mode)
        draw_light_text(surface, 1, 29,
                        "KIOSK MODE  TOUCH CONTROLLER TO EXIT");
    else
        draw_light_text(surface, 1, 29,
                        "START CTRL  C LR POS/UD RANGE  Z BANK");
}

static void render_browser(surface_t *surface, const UiSnapshot *snapshot)
{
    graphics_fill_screen(surface, white());
    draw_section(surface, 1, 1, "SAMPLES");
    int count = (int)snapshot->bank->sample_count;
    int first = snapshot->ui->browser_index - 10;
    if (first < 0)
        first = 0;
    if (first > count - 20)
        first = count - 20;
    if (first < 0)
        first = 0;
    for (int row = 0; row < 20 && first + row < count; ++row) {
        int index = first + row;
        char line[48];
        snprintf(line, sizeof(line), "%c %02d %-31.31s",
                 index == snapshot->ui->sample_index ? 'C' : ' ',
                 index + 1, snapshot->bank->entries[index].name);
        draw_text(surface, 1, row + 3, line,
                  index == snapshot->ui->browser_index);
    }
    draw_text(surface, 1, 28, "UP/DOWN SELECT  A/B LOAD  Z CANCEL",
              false);
}

void ui_render(surface_t *surface, const UiSnapshot *snapshot)
{
    if (snapshot->ui->view == UI_VIEW_CONTROL)
        render_control(surface, snapshot);
    else if (snapshot->ui->view == UI_VIEW_WAVEFORM)
        render_waveform(surface, snapshot);
    else
        render_browser(surface, snapshot);
}
