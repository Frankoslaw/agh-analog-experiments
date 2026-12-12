#ifndef DSP_CORE_H
#define DSP_CORE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    const float *coefficients;
    float *history;
    size_t tap_count;
    size_t next_slot;
} ad_fir_filter_t;

void ad_fir_init(ad_fir_filter_t *filter, const float *coefficients,
                 float *history, size_t tap_count);
float ad_fir_process(ad_fir_filter_t *filter, float input);

typedef struct {
    uint16_t kind;
    const void *payload;
    size_t payload_size;
} ad_message_t;

typedef bool (*ad_transport_send_fn)(void *context, const ad_message_t *message);
typedef struct {
    void *context;
    ad_transport_send_fn send;
} ad_transport_t;

// Dispatch is synchronous. The transport must consume the payload before
// returning. It is responsible for encoding and the physical connection.
bool ad_send_message(const ad_transport_t *transport, const ad_message_t *message);

enum { AD_MESSAGE_IQ_SAMPLE = 1, AD_MESSAGE_RESPONSE = 2 };
enum {
    AD_COMMAND_SET_TAPS = 1,
    AD_COMMAND_SET_DEMOD = 2,
    AD_COMMAND_RUN_COUNT = 3,
    AD_COMMAND_RUN_FOREVER = 4,
    AD_COMMAND_STOP = 5,
    AD_COMMAND_STATUS = 6,
    AD_COMMAND_RESET = 7,
};
enum {
    AD_STATUS_OK = 0,
    AD_STATUS_BAD_COMMAND = 1,
    AD_STATUS_BAD_PAYLOAD = 2,
    AD_STATUS_COMPLETE = 3,
};
enum {
    AD_STAGE_MIX_I = 1,
    AD_STAGE_MIX_Q = 2,
    AD_STAGE_FILTER_I = 4,
    AD_STAGE_FILTER_Q = 8,
    AD_STAGE_ALL = 15,
    AD_MAX_TAPS = 64,
};

typedef struct {
    uint32_t index;
    float rf;
    float i_source;
    float q_source;
    float i_demod;
    float q_demod;
} ad_iq_sample_t;

typedef struct {
    float i_gain;
    float q_gain;
    uint32_t stages;
} ad_demod_config_t;

typedef struct {
    uint16_t kind;
    uint32_t count;
    const void *payload;
    size_t payload_size;
} ad_command_t;

typedef struct {
    uint16_t command_kind;
    uint16_t status;
    uint32_t run_mode;
    uint32_t remaining;
    uint32_t tap_count;
    uint32_t stages;
    float i_gain;
    float q_gain;
} ad_response_t;

void ad_demod_init(void);
bool ad_handle_command(const ad_command_t *command, const ad_transport_t *transport);
bool ad_is_running(void);
bool ad_run_next(const ad_transport_t *transport);

#ifdef __cplusplus
}
#endif

#endif
