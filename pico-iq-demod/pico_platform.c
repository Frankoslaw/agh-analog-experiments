#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dsp_core.h"
#include "pico/stdio_usb.h"
#include "pico/stdlib.h"

#define PRINT_INTERVAL_MS 5u
#define COMMAND_LINE_SIZE 2048u

static char command_line[COMMAND_LINE_SIZE];
static size_t command_length;
static bool dropping_line;

static bool parse_float(const char *text, float *value) {
    char *end;
    errno = 0;
    *value = strtof(text, &end);
    return text != end && *end == '\0' && errno != ERANGE && isfinite(*value);
}

static bool parse_u32(const char *text, uint32_t *value) {
    if (*text == '-' || *text == '+') return false;
    char *end;
    errno = 0;
    const unsigned long parsed = strtoul(text, &end, 10);
    if (text == end || *end != '\0' || errno == ERANGE || parsed > UINT32_MAX) return false;
    *value = (uint32_t)parsed;
    return true;
}

static bool usb_send(void *context, const ad_message_t *message) {
    (void)context;
    if (!message->payload) return false;
    if (message->kind == AD_MESSAGE_IQ_SAMPLE && message->payload_size == sizeof(ad_iq_sample_t)) {
        const ad_iq_sample_t *sample = message->payload;
        return printf("%lu,%.6f,%.6f,%.6f,%.6f,%.6f\n",
                      (unsigned long)sample->index, (double)sample->rf,
                      (double)sample->i_source, (double)sample->q_source,
                      (double)sample->i_demod, (double)sample->q_demod) >= 0;
    }
    if (message->kind == AD_MESSAGE_RESPONSE && message->payload_size == sizeof(ad_response_t)) {
        const ad_response_t *response = message->payload;
        return printf("RSP,%u,%u,%lu,%lu,%lu,%lu,%.6f,%.6f\n",
                      response->command_kind, response->status,
                      (unsigned long)response->run_mode, (unsigned long)response->remaining,
                      (unsigned long)response->tap_count, (unsigned long)response->stages,
                      (double)response->i_gain, (double)response->q_gain) >= 0;
    }
    return false;
}

static void handle_line(const ad_transport_t *transport) {
    char *word = strtok(command_line, " \t");
    if (!word) return;
    ad_command_t command = {0};
    float taps[AD_MAX_TAPS];
    ad_demod_config_t config;

    if (strcmp(word, "TAPS") == 0) {
        while ((word = strtok(NULL, " \t")) != NULL) {
            if (command.count == AD_MAX_TAPS || !parse_float(word, &taps[command.count])) goto syntax_error;
            ++command.count;
        }
        if (command.count == 0) goto syntax_error;
        command.kind = AD_COMMAND_SET_TAPS;
        command.payload = taps;
        command.payload_size = command.count * sizeof(float);
    } else if (strcmp(word, "DEMOD") == 0) {
        word = strtok(NULL, " \t");
        if (!word || !parse_float(word, &config.i_gain)) goto syntax_error;
        word = strtok(NULL, " \t");
        if (!word || !parse_float(word, &config.q_gain)) goto syntax_error;
        word = strtok(NULL, " \t");
        if (!word || !parse_u32(word, &config.stages) || config.stages > AD_STAGE_ALL || strtok(NULL, " \t")) goto syntax_error;
        command.kind = AD_COMMAND_SET_DEMOD;
        command.payload = &config;
        command.payload_size = sizeof(config);
    } else if (strcmp(word, "RUN") == 0) {
        word = strtok(NULL, " \t");
        if (!word || strtok(NULL, " \t")) goto syntax_error;
        if (strcmp(word, "FOREVER") == 0) {
            command.kind = AD_COMMAND_RUN_FOREVER;
        } else {
            if (!parse_u32(word, &command.count) || command.count == 0) goto syntax_error;
            command.kind = AD_COMMAND_RUN_COUNT;
        }
    } else if (strcmp(word, "STOP") == 0) {
        if (strtok(NULL, " \t")) goto syntax_error;
        command.kind = AD_COMMAND_STOP;
    } else if (strcmp(word, "STATUS") == 0) {
        if (strtok(NULL, " \t")) goto syntax_error;
        command.kind = AD_COMMAND_STATUS;
    } else if (strcmp(word, "RESET") == 0) {
        if (strtok(NULL, " \t")) goto syntax_error;
        command.kind = AD_COMMAND_RESET;
    } else goto syntax_error;

    ad_handle_command(&command, transport);
    return;

syntax_error:
    puts("ERR,syntax");
}

static void poll_commands(const ad_transport_t *transport) {
    int input;
    while ((input = getchar_timeout_us(0)) != PICO_ERROR_TIMEOUT) {
        if (input == '\n' || input == '\r') {
            if (!dropping_line && command_length != 0) {
                command_line[command_length] = '\0';
                handle_line(transport);
            }
            command_length = 0;
            dropping_line = false;
        } else if (!dropping_line && isprint((unsigned char)input)) {
            if (command_length + 1 < sizeof(command_line)) {
                command_line[command_length++] = (char)input;
            } else {
                puts("ERR,line-too-long");
                dropping_line = true;
            }
        }
    }
}

int main(void) {
    stdio_init_all();
    ad_demod_init();
    const ad_transport_t transport = { .context = NULL, .send = usb_send };

    while (true) {
        if (!stdio_usb_connected()) {
            sleep_ms(100);
            continue;
        }

        puts("index,rf,i_source,q_source,i_demod,q_demod");
        while (stdio_usb_connected()) {
            poll_commands(&transport);
            if (ad_is_running()) {
                ad_run_next(&transport);
                sleep_ms(PRINT_INTERVAL_MS);
            } else {
                sleep_ms(1);
            }
        }
    }
}
