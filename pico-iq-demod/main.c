#include <math.h>
#include <stdint.h>
#include <stdio.h>

#include "fir.h"
#include "pico/stdio_usb.h"
#include "pico/stdlib.h"

// Matches the mixed-I/Q case in playbooks/quadrature-modulation.ipynb.
// Virtual fs = 500 kHz; carrier = fs/4 = 125 kHz.
#define BUFFER_SIZE 4000u
#define TAP_COUNT 41u
#define PRINT_INTERVAL_MS 5u

// scipy.signal.firwin(41, 30000, window="hamming", fs=500000)
static const float lowpass_taps[TAP_COUNT] = {
    0.001207242819f, 0.001102427256f, 0.0008706909586f,
    0.000304471344f, -0.0008279296758f, -0.002670239682f,
    -0.005160141102f, -0.007940851493f, -0.01033492478f,
    -0.01140065723f, -0.01007258078f, -0.00536620009f,
    0.003391431624f, 0.01635467091f, 0.03302528217f,
    0.05222949656f, 0.0722230323f, 0.09091459479f,
    0.1061725387f, 0.116159983f, 0.1196353247f,
    0.116159983f, 0.1061725387f, 0.09091459479f,
    0.0722230323f, 0.05222949656f, 0.03302528217f,
    0.01635467091f, 0.003391431624f, -0.00536620009f,
    -0.01007258078f, -0.01140065723f, -0.01033492478f,
    -0.007940851493f, -0.005160141102f, -0.002670239682f,
    -0.0008279296758f, 0.000304471344f, 0.0008706909586f,
    0.001102427256f, 0.001207242819f,
};

static const float carrier_cos[4] = {1.0f, 0.0f, -1.0f, 0.0f};
static const float carrier_sin[4] = {0.0f, 1.0f, 0.0f, -1.0f};

static float i_buffer[BUFFER_SIZE];
static float q_buffer[BUFFER_SIZE];
static float rf_buffer[BUFFER_SIZE];
static float i_history[TAP_COUNT];
static float q_history[TAP_COUNT];
static fir_filter_t i_filter;
static fir_filter_t q_filter;

static void make_signal(void) {
    const float two_pi = 6.2831853071795864769f;
    for (uint32_t i = 0; i < BUFFER_SIZE; ++i) {
        // 2 kHz square I has a 250-sample period, including zero crossings.
        const uint32_t square_phase = i % 250u;
        i_buffer[i] = (square_phase == 0u || square_phase == 125u)
                    ? 0.0f : (square_phase < 125u ? 0.5f : -0.5f);
        // 5 kHz sine Q has a 100-sample period.
        q_buffer[i] = 0.5f * sinf(two_pi * (float)(i % 100u) / 100.0f);
        rf_buffer[i] = i_buffer[i] * carrier_cos[i % 4u]
                     - q_buffer[i] * carrier_sin[i % 4u];
    }
}

int main(void) {
    stdio_init_all();
    make_signal();
    fir_filter_init(&i_filter, lowpass_taps, i_history, TAP_COUNT);
    fir_filter_init(&q_filter, lowpass_taps, q_history, TAP_COUNT);

    uint32_t sample_index = 0;
    while (true) {
        if (!stdio_usb_connected()) {
            sleep_ms(100);
            continue;
        }

        puts("index,rf,i_source,q_source,i_demod,q_demod");
        while (stdio_usb_connected()) {
            const float rf = rf_buffer[sample_index];
            const float i_mixed = 2.0f * rf * carrier_cos[sample_index % 4u];
            const float q_mixed = -2.0f * rf * carrier_sin[sample_index % 4u];
            const float i_demod = fir_filter_process(&i_filter, i_mixed);
            const float q_demod = fir_filter_process(&q_filter, q_mixed);

            printf("%lu,%.6f,%.6f,%.6f,%.6f,%.6f\n",
                   (unsigned long)sample_index, (double)rf,
                   (double)i_buffer[sample_index], (double)q_buffer[sample_index],
                   (double)i_demod, (double)q_demod);

            sample_index = (sample_index + 1u) % BUFFER_SIZE;
            sleep_ms(PRINT_INTERVAL_MS);
        }
    }
}
