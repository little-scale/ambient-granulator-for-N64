#include "parameters.h"

#include <stdio.h>
#include <stdlib.h>

const ParameterDefinition parameter_definitions[PARAM_COUNT] = {
    { "RANGE",    -128,  128,  1,  16,  1, 0 },
    { "PITCH",     -24,   24,  1,  12,  2, 0 },
    { "FINE",      -100,  100,  1,  10,  3, 0 },
    { "P DEV",       0,   12,  1,   4,  4, 0 },
    { "F DEV",       0,  100,  1,  10,  5, 0 },
    { "CLOCK",       0,    1,  1,   1,  7, 0 },
    { "BPM",        40,  240,  1,  10,  8, 0 },
    { "DIV",         0,    3,  1,   1,  9, 0 },
    { "INTERVAL",   20, 1000, 10, 100, 10, 0 },
    { "JITTER",      0,  100,  5,  20, 11, 0 },
    { "GRAINS",      1,   32,  1,   4, 13, 0 },
    { "LENGTH",     20,  500, 10, 100,  1, 1 },
    { "ATTACK",      0,   50,  5,  20,  2, 1 },
    { "RELEASE",     0,   50,  5,  20,  3, 1 },
    { "GAIN",      -24,   18,  1,   6,  4, 1 },
    { "VOL",         0,  200,  1,  10,  5, 1 },
    { "PAN",      -100,  100,  1,  10,  6, 1 },
    { "PN DEV",      0,  100,  1,  10,  7, 1 },
    { "REV",         0,  100,  1,  10,  9, 1 },
    { "FEEDBACK",    0,  999,  1,  10, 10, 1 },
    { "SIZE",        0,  100,  1,  10, 11, 1 },
    { "DAMP",        0,  100,  1,  10, 12, 1 },
    { "FREEZE",      0,    1,  1,   1, 13, 1 },
    { "HPF",         0, 4000, 50, 500, 14, 1 },
    { "LPF",       200, 8000, 50, 500, 15, 1 },
};

const int parameter_divisions[4] = { 8, 16, 32, 64 };

void parameters_reset(ParameterState *state)
{
    static const int defaults[PARAM_COUNT] = {
        24, 0, 0, 0, 0, 1, 98, 0, 120, 20, 8,
        420, 50, 50, 0, 100, 0, 50,
        100, 999, 100, 10, 0, 0, 8000
    };
    for (int index = 0; index < PARAM_COUNT; ++index)
        state->value[index] = defaults[index];
}

void parameters_nudge(ParameterState *state, ParameterId id, int amount)
{
    int value = state->value[id] + amount;
    if (value < parameter_definitions[id].minimum)
        value = parameter_definitions[id].minimum;
    if (value > parameter_definitions[id].maximum)
        value = parameter_definitions[id].maximum;
    state->value[id] = value;
}

ParameterId parameters_move(ParameterId current, int horizontal, int vertical)
{
    int current_column = parameter_definitions[current].column;
    int current_row = parameter_definitions[current].row;
    int best = -1;
    int best_distance = 1000;

    if (horizontal != 0) {
        int target_column = current_column + horizontal;
        if (target_column >= 0 && target_column <= 1) {
            for (int index = 0; index < PARAM_COUNT; ++index) {
                int distance;
                if (parameter_definitions[index].column != target_column)
                    continue;
                distance = abs((int)parameter_definitions[index].row
                               - current_row);
                if (distance < best_distance) {
                    best = index;
                    best_distance = distance;
                }
            }
            if (best >= 0)
                current = (ParameterId)best;
        }
    }

    if (vertical != 0) {
        current_column = parameter_definitions[current].column;
        current_row = parameter_definitions[current].row;
        best = -1;
        best_distance = 1000;
        for (int index = 0; index < PARAM_COUNT; ++index) {
            int delta;
            if (parameter_definitions[index].column != current_column)
                continue;
            delta = (int)parameter_definitions[index].row - current_row;
            if ((vertical > 0 && delta > 0)
                    || (vertical < 0 && delta < 0)) {
                int distance = abs(delta);
                if (distance < best_distance) {
                    best = index;
                    best_distance = distance;
                }
            }
        }
        if (best < 0) {
            int extreme = vertical > 0 ? 1000 : -1;
            for (int index = 0; index < PARAM_COUNT; ++index) {
                int row = parameter_definitions[index].row;
                if (parameter_definitions[index].column != current_column)
                    continue;
                if ((vertical > 0 && row < extreme)
                        || (vertical < 0 && row > extreme)) {
                    best = index;
                    extreme = row;
                }
            }
        }
        if (best >= 0)
            current = (ParameterId)best;
    }

    return current;
}

void parameters_format(const ParameterState *state, ParameterId id,
                       char *text, size_t size)
{
    int value = state->value[id];
    if (id == PARAM_RANGE && value > 0)
        snprintf(text, size, "+-%d", value);
    else if (id == PARAM_CLOCK)
        snprintf(text, size, "%s", value ? "SYNC" : "FREE");
    else if (id == PARAM_DIVISION)
        snprintf(text, size, "1/%d", parameter_divisions[value]);
    else if (id == PARAM_REVERB_FREEZE)
        snprintf(text, size, "%s", value ? "ON" : "OFF");
    else if ((id == PARAM_HIGHPASS && value == 0)
             || (id == PARAM_LOWPASS && value >= 8000))
        snprintf(text, size, "OFF");
    else if (id == PARAM_REVERB_FEEDBACK)
        snprintf(text, size, "%d.%d%%", value / 10, value % 10);
    else if (id == PARAM_GAIN)
        snprintf(text, size, "%+dDB", value);
    else if (id == PARAM_PITCH || id == PARAM_PITCH_DEVIATION)
        snprintf(text, size, "%+dST", value);
    else if (id == PARAM_FINE)
        snprintf(text, size, "%+dCT", value);
    else if (id == PARAM_FINE_DEVIATION)
        snprintf(text, size, "%dCT", value);
    else if (id == PARAM_INTERVAL || id == PARAM_LENGTH)
        snprintf(text, size, "%dMS", value);
    else if (id == PARAM_RANGE)
        snprintf(text, size, "%dPX", value);
    else if (id == PARAM_JITTER || id == PARAM_ATTACK
             || id == PARAM_RELEASE || id == PARAM_VOLUME
             || id == PARAM_PAN || id == PARAM_PAN_DEVIATION
             || id == PARAM_REVERB || id == PARAM_REVERB_SIZE
             || id == PARAM_REVERB_DAMP)
        snprintf(text, size, "%d%%", value);
    else if (id == PARAM_HIGHPASS || id == PARAM_LOWPASS)
        snprintf(text, size, "%dHZ", value);
    else
        snprintf(text, size, "%d", value);
}

