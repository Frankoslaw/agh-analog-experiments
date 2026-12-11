#include "fir.h"

#include <string.h>

void fir_filter_init(fir_filter_t *filter, const float *coefficients,
                     float *history, size_t tap_count) {
    filter->coefficients = coefficients;
    filter->history = history;
    filter->tap_count = tap_count;
    filter->next_slot = 0;
    memset(history, 0, tap_count * sizeof(*history));
}

float fir_filter_process(fir_filter_t *filter, float input) {
    filter->history[filter->next_slot] = input;

    float sum = 0.0f;
    size_t slot = filter->next_slot;
    for (size_t tap = 0; tap < filter->tap_count; ++tap) {
        sum += filter->coefficients[tap] * filter->history[slot];
        slot = (slot == 0) ? filter->tap_count - 1 : slot - 1;
    }
    filter->next_slot = (filter->next_slot + 1) % filter->tap_count;
    return sum;
}
