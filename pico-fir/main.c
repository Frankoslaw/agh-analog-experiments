#include <math.h>
#include <stdint.h>
#include <stdio.h>

#include "pico/stdio_usb.h"
#include "pico/stdlib.h"
#include "fir.h"

// Matches the hand-built ten-tap FIR in playbooks/fir-filters.ipynb.
#define TAP_COUNT 10u
#define BUFFER_SIZE 4000u
#define PRINT_INTERVAL_MS 5u

static const float tap_weights[TAP_COUNT] = {
    1.0f / 30.0f, 2.0f / 30.0f, 3.0f / 30.0f, 4.0f / 30.0f, 5.0f / 30.0f,
    5.0f / 30.0f, 4.0f / 30.0f, 3.0f / 30.0f, 2.0f / 30.0f, 1.0f / 30.0f,
};

static float signal_buffer[BUFFER_SIZE];
static float history[TAP_COUNT];
static fir_filter_t filter;

static void make_signal(void) {
    const float two_pi = 6.2831853071795864769f;
    for (uint32_t i = 0; i < BUFFER_SIZE; ++i) {
        // At 500 kHz, the tones advance by 1/100 and 9/20 cycle per sample.
        // Reduce phase first so the buffer repeats without large-angle rounding.
        const float low_phase = (float)(i % 100u) / 100.0f;
        const float high_phase = (float)((9u * i) % 20u) / 20.0f;
        signal_buffer[i] = 0.4f * sinf(two_pi * low_phase)
                         + 0.4f * sinf(two_pi * high_phase);
    }
}

int main(void) {
    stdio_init_all();
    make_signal();
    fir_filter_init(&filter, tap_weights, history, TAP_COUNT);

    uint32_t sample_index = 0;
    while (true) {
        // Wait for a terminal so samples are not silently discarded at startup.
        if (!stdio_usb_connected()) {
            sleep_ms(100);
            continue;
        }

        // TODO: move the data transfer to second core as to not affect demod performance
        puts("index,input,filtered");
        while (stdio_usb_connected()) {
            // TODO: this should not be done by CPU but rather DMA + PIO and eighter ADC or some hardcoded buffer (could be realized as frames over usb for dynamic mocked data)
            const float input = signal_buffer[sample_index];
            const float output = fir_filter_process(&filter, input);

            // TODO: this should be custom binary frame and run on second core
            printf("%lu,%.6f,%.6f\n", (unsigned long)sample_index,
                   (double)input, (double)output);

            sample_index = (sample_index + 1u) % BUFFER_SIZE;

            // TODO: this should not wase cpu cycles but rather be driven via PIO + IRQ
            sleep_ms(PRINT_INTERVAL_MS);
        }
    }
}
