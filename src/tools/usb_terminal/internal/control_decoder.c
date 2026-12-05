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

static void process_non_esc_byte(control_decoder_t * decoder, uint8_t data);
static void process_csi_byte(control_decoder_t * decoder, uint8_t byte);
static void report_csi_event(control_decoder_t * decoder, uint8_t final_byte);

// Reset the decoder to its ordinary input state.
static void reset_decoder(control_decoder_t * decoder) {
    decoder->state = DECODER_STATE_NORMAL;
    decoder->parameter = 0;
    decoder->parameter_invalid = false;
}

// Initializes the parser and registers the input handler.
bool control_decoder_init(
    control_decoder_t * decoder,
    control_decoder_handler_t input_handler) {
    if (decoder == NULL || input_handler == NULL) return false;

    decoder->input_handler = input_handler;
    reset_decoder(decoder);

    return true;
}

// Parse raw input while retaining incomplete escape sequences between calls.
void control_decoder_parse(control_decoder_t * decoder, uint8_t const * data, size_t size) {
    if (decoder == NULL || decoder->input_handler == NULL || data == NULL) return;

    size_t data_start = 0;
    size_t data_size = 0;

    for (size_t i = 0; i < size; i++) {
        uint8_t received_byte = data[i];

        // Collect consecutive ordinary bytes into one callback.
        if (decoder->state == DECODER_STATE_NORMAL &&
            received_byte != TERMINAL_ESCAPE_CHARACTER &&
            received_byte != TERMINAL_BS_CHARACTER &&
            received_byte != TERMINAL_DEL_CHARACTER) {
            if (data_size == 0) data_start = i;
            data_size++;
            continue;
        }

        // Flush ordinary data before processing a control character.
        if (data_size > 0) {
            decoder->input_handler(CONTROL_DATA, &data[data_start], data_size);
            data_size = 0;
        }

        // Normal input: e.g. 'a' (0x61).
        if (decoder->state == DECODER_STATE_NORMAL) {
            // ESC starts an escape sequence: 0x1B.
            if (received_byte == TERMINAL_ESCAPE_CHARACTER) {
                decoder->state = DECODER_STATE_ESCAPE;
            // Any other byte is ordinary input: e.g. 'a' (0x61).
            } else process_non_esc_byte(decoder, received_byte);
        // After ESC, '[' (0x5B) starts a CSI sequence.
        } else if (decoder->state == DECODER_STATE_ESCAPE) {
            if (received_byte == TERMINAL_CSI_SEQUENCE_START) {
                reset_decoder(decoder);
                decoder->state = DECODER_STATE_CSI;
            // A second ESC keeps the parser in the escape state: 0x1B.
            } else if (received_byte == TERMINAL_ESCAPE_CHARACTER) {
                decoder->state = DECODER_STATE_ESCAPE;
            // Any other byte cancels the escape sequence and is ordinary input: e.g. 'a' (0x61).
            } else {
                reset_decoder(decoder);
                process_non_esc_byte(decoder, received_byte);
            }
        // CSI processing: e.g. 'D' (0x44) in ESC [ D.
        } else if (decoder->state == DECODER_STATE_CSI) {
            // ESC starts a new escape sequence: 0x1B.
            if (received_byte == TERMINAL_ESCAPE_CHARACTER) {
                reset_decoder(decoder);
                decoder->state = DECODER_STATE_ESCAPE;
            } else {
                process_csi_byte(decoder, received_byte);
            }
        }
    }

    // Flush the final ordinary data block.
    if (data_size > 0)
        decoder->input_handler(CONTROL_DATA, &data[data_start], data_size);
}

// Process bytes that are not part of an ESC sequence.
static void process_non_esc_byte(control_decoder_t * decoder, uint8_t data) {
    if (data == TERMINAL_BS_CHARACTER || data == TERMINAL_DEL_CHARACTER) {
        decoder->input_handler(CONTROL_BACKSPACE, NULL, 0);
        return;
    }

    decoder->input_handler(CONTROL_DATA, &data, 1);
}

// Parse CSI parameters and dispatch only the supported key sequences.
static void process_csi_byte(control_decoder_t * decoder, uint8_t byte) {
    // Check whether the received character is a decimal digit.
    if (isdigit((unsigned char)byte)) {
        // Append the received decimal digit to the parameter.
        uint32_t parameter =
            (uint32_t)decoder->parameter * 10 + byte - '0';

        if (parameter > TERMINAL_CSI_PARAMETER_MAX_VALUE) {
            decoder->parameter_invalid = true;
        } else decoder->parameter = parameter;
    // Check whether the received character is a CSI final byte.
    } else if (isprint((unsigned char)byte) && TERMINAL_CSI_FINAL_BYTE_RANGE(byte)) {
        if (!decoder->parameter_invalid) report_csi_event(decoder, byte);
        reset_decoder(decoder);
    // Unsupported CSI byte, including ';' (multiple parameters are not supported).
    } else decoder->parameter_invalid = true;
}

// Translate supported CSI final bytes into editor events.
static void report_csi_event(control_decoder_t * decoder, uint8_t final_byte) {
    switch (final_byte) {
        case TERMINAL_CSI_CURSOR_UP:
            decoder->input_handler(CONTROL_UP, NULL, 0); break;
        case TERMINAL_CSI_CURSOR_DOWN:
            decoder->input_handler(CONTROL_DOWN, NULL, 0); break;
        case TERMINAL_CSI_CURSOR_FORWARD:
            decoder->input_handler(CONTROL_RIGHT, NULL, 0); break;
        case TERMINAL_CSI_CURSOR_BACKWARD:
            decoder->input_handler(CONTROL_LEFT, NULL, 0); break;
        case TERMINAL_CSI_CURSOR_HOME:
            decoder->input_handler(CONTROL_HOME, NULL, 0); break;
        case TERMINAL_CSI_CURSOR_END:
            decoder->input_handler(CONTROL_END, NULL, 0); break;
        case TERMINAL_CSI_DELETE_FINAL_BYTE:
            switch (decoder->parameter) {
                case TERMINAL_CSI_INSERT_PARAMETER: break; // INSERT is not supported.
                case TERMINAL_CSI_DELETE_PARAMETER: decoder->input_handler(CONTROL_DELETE, NULL, 0); break;
                default: break;
            } break;
        default: break;
    }
}
