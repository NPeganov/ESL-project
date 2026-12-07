#include <ctype.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "control_decoder.h"
#include "terminal_escape.h"

typedef enum {
    DECODER_STATE_NORMAL,
    DECODER_STATE_ESCAPE,
    DECODER_STATE_CSI
} control_decoder_state_t;

static void process_escape_byte(control_decoder_t * decoder, uint8_t byte);
static void process_csi_state_byte(control_decoder_t * decoder, uint8_t byte);
static void process_csi_byte(control_decoder_t * decoder, uint8_t byte);
static void report_csi_event(control_decoder_t * decoder, uint8_t final_byte);

// Reset escape-sequence parsing and return to ordinary input.
static void reset_decoder(control_decoder_t * decoder) {
    decoder->state = DECODER_STATE_NORMAL;
    decoder->parameter = 0;
    decoder->parameter_invalid = false;
}

// Initialize the decoder and register the event handler.
bool control_decoder_init(
    control_decoder_t * decoder,
    control_decoder_handler_t event_handler) {
    if (decoder == NULL || event_handler == NULL) return false;

    decoder->event_handler = event_handler;
    reset_decoder(decoder);

    return true;
}

// Decode input bytes, preserving incomplete escape sequences between calls.
void control_decoder_parse(control_decoder_t * decoder, uint8_t const * data, size_t size) {
    if (decoder == NULL || decoder->event_handler == NULL || data == NULL) return;

    size_t data_start = 0;
    size_t data_size = 0;

    for (size_t i = 0; i < size; i++) {
        uint8_t received_byte = data[i];

        switch (decoder->state) {
            case DECODER_STATE_NORMAL:
                // Accumulate consecutive ordinary bytes for a single callback.
                if (received_byte != TERMINAL_ESCAPE_CHARACTER &&
                    received_byte != TERMINAL_BS_CHARACTER &&
                    received_byte != TERMINAL_DEL_CHARACTER) {
                    if (data_size == 0) data_start = i;
                    data_size++;
                } else {
                    // Deliver pending data before handling ESC, Backspace, or Delete.
                    if (data_size > 0) {
                        decoder->event_handler(CONTROL_DATA, &data[data_start], data_size);
                        data_size = 0;
                    }

                    // ESC starts an escape sequence: 0x1B.
                    if (received_byte == TERMINAL_ESCAPE_CHARACTER) {
                        decoder->state = DECODER_STATE_ESCAPE;
                    // Treat Backspace and Delete bytes as the same control event.
                    } else {
                        decoder->event_handler(CONTROL_BACKSPACE, NULL, 0);
                    }
                }
                break;

            case DECODER_STATE_ESCAPE:
                process_escape_byte(decoder, received_byte);
                break;

            case DECODER_STATE_CSI:
                process_csi_state_byte(decoder, received_byte);
                break;
        }
    }

    // Deliver any ordinary data remaining at the end of this input block.
    if (data_size > 0)
        decoder->event_handler(CONTROL_DATA, &data[data_start], data_size);
}

// Handle the byte immediately following ESC.
static void process_escape_byte(control_decoder_t * decoder, uint8_t byte) {
    // '[' (0x5B) starts a CSI sequence.
    if (byte == TERMINAL_CSI_SEQUENCE_START) {
        reset_decoder(decoder);
        decoder->state = DECODER_STATE_CSI;
    // A second ESC starts a new escape sequence.
    } else if (byte == TERMINAL_ESCAPE_CHARACTER) {
        decoder->state = DECODER_STATE_ESCAPE;
    // Cancel the escape sequence; forward the byte as data, or as Backspace for BS/DEL.
    } else {
        reset_decoder(decoder);
        if (byte == TERMINAL_BS_CHARACTER || byte == TERMINAL_DEL_CHARACTER) {
            decoder->event_handler(CONTROL_BACKSPACE, NULL, 0);
        } else decoder->event_handler(CONTROL_DATA, &byte, 1);
    }
}

// Handle a byte received while parsing a CSI sequence.
static void process_csi_state_byte(control_decoder_t * decoder, uint8_t byte) {
    // ESC abandons the current CSI sequence and starts a new escape sequence.
    if (byte == TERMINAL_ESCAPE_CHARACTER) {
        reset_decoder(decoder);
        decoder->state = DECODER_STATE_ESCAPE;
    } else {
        process_csi_byte(decoder, byte);
    }
}

// Parse CSI parameters and dispatch only the supported key sequences.
static void process_csi_byte(control_decoder_t * decoder, uint8_t byte) {
    // Decimal digits are accumulated as the CSI parameter.
    if (isdigit((unsigned char)byte)) {
        // Append the digit to the current parameter value.
        uint32_t parameter =
            (uint32_t)decoder->parameter * 10 + byte - '0';

        if (parameter > TERMINAL_CSI_PARAMETER_MAX_VALUE) {
            decoder->parameter_invalid = true;
        } else decoder->parameter = parameter;
    // A final byte completes the CSI sequence.
    } else if (isprint((unsigned char)byte) && TERMINAL_CSI_FINAL_BYTE_RANGE(byte)) {
        if (!decoder->parameter_invalid) report_csi_event(decoder, byte);
        reset_decoder(decoder);
    // Mark unsupported input as invalid; keep consuming bytes until the final byte.
    } else decoder->parameter_invalid = true;
}

// Translate supported CSI final bytes into editor events.
static void report_csi_event(control_decoder_t * decoder, uint8_t final_byte) {
    switch (final_byte) {
        case TERMINAL_CSI_CURSOR_UP:
            decoder->event_handler(CONTROL_UP, NULL, 0); break;
        case TERMINAL_CSI_CURSOR_DOWN:
            decoder->event_handler(CONTROL_DOWN, NULL, 0); break;
        case TERMINAL_CSI_CURSOR_FORWARD:
            decoder->event_handler(CONTROL_RIGHT, NULL, 0); break;
        case TERMINAL_CSI_CURSOR_BACKWARD:
            decoder->event_handler(CONTROL_LEFT, NULL, 0); break;
        case TERMINAL_CSI_CURSOR_HOME:
            decoder->event_handler(CONTROL_HOME, NULL, 0); break;
        case TERMINAL_CSI_CURSOR_END:
            decoder->event_handler(CONTROL_END, NULL, 0); break;
        case TERMINAL_CSI_DELETE_FINAL_BYTE:
            switch (decoder->parameter) {
                case TERMINAL_CSI_INSERT_PARAMETER: break; // INSERT is not supported.
                case TERMINAL_CSI_DELETE_PARAMETER: decoder->event_handler(CONTROL_DELETE, NULL, 0); break;
                default: break;
            } break;
        default: break;
    }
}
