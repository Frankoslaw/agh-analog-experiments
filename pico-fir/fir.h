#ifndef PICO_FIR_FIR_H
#define PICO_FIR_FIR_H

#include <stddef.h>

// Storage belongs to the caller, so multiple independent filter channels can
// use the same coefficient array without allocating memory at runtime.
typedef struct {
    const float *coefficients;
    float *history;
    size_t tap_count;
    size_t next_slot;
} fir_filter_t;

void fir_filter_init(fir_filter_t *filter, const float *coefficients,
                     float *history, size_t tap_count);
float fir_filter_process(fir_filter_t *filter, float input);

#endif
