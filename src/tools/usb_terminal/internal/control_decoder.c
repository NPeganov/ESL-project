#include <ctype.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "control_decoder.h"
#include "tools/usb_logger/usb_logger.h"
#include "terminal_escape.h"

typedef enum {
    CONTROL_DECODER_STATE_NORMAL,
    CONTROL_DECODER_STATE_ESCAPE,
    CONTROL_DECODER_STATE_CSI
} control_decoder_state_t;

// Internal function declarations.
static void process_non_esc_byte(control_decoder_t * decoder, uint8_t data);
static void process_csi_byte(control_decoder_t * decoder, uint8_t byte);
static void report_csi_event(control_decoder_t * decoder, uint8_t final_byte);

// Reset the decoder to its ordinary input state.
static void reset_decoder(control_decoder_t * decoder) {
    decoder->state = CONTROL_DECODER_STATE_NORMAL;
    decoder->parameter = 0;
    decoder->parameter_present = false;
    decoder->parameter_invalid = false;
}

// Initializes the parser and registers the event handler.
bool control_decoder_init(
    control_decoder_t * decoder,
    control_decoder_handler_t handler) {
    if (decoder == NULL || handler == NULL) return false;

    decoder->handler = handler;
    reset_decoder(decoder);

    return true;
}

// Parse raw input while retaining incomplete escape sequences between calls.
void control_decoder_parse(control_decoder_t * decoder, uint8_t const * data, size_t size) {
    if (decoder == NULL || decoder->handler == NULL || data == NULL) return;

    for (size_t i = 0; i < size; i++) {
        uint8_t received_byte = data[i];

        // Normal input: e.g. 'a' (0x61).
        if (decoder->state == CONTROL_DECODER_STATE_NORMAL) {
            // ESC starts an escape sequence: 0x1B.
            if (received_byte == TERMINAL_ESCAPE_CHARACTER) {
                decoder->state = CONTROL_DECODER_STATE_ESCAPE;
            // Any other byte is ordinary input: e.g. 'a' (0x61).
            } else process_non_esc_byte(decoder, received_byte);
        // After ESC, '[' (0x5B) starts a CSI sequence.
        } else if (decoder->state == CONTROL_DECODER_STATE_ESCAPE) {
            if (received_byte == TERMINAL_CSI_SEQUENCE_START) {
                reset_decoder(decoder);
                decoder->state = CONTROL_DECODER_STATE_CSI;
            // A second ESC keeps the parser in the escape state: 0x1B.
            } else if (received_byte == TERMINAL_ESCAPE_CHARACTER) {
                decoder->state = CONTROL_DECODER_STATE_ESCAPE;
            // Any other byte cancels the escape sequence and is ordinary input: e.g. 'a' (0x61).
            } else {
                reset_decoder(decoder);
                process_non_esc_byte(decoder, received_byte);
            }
        // CSI processing: e.g. 'D' (0x44) in ESC [ D.
        } else if (decoder->state == CONTROL_DECODER_STATE_CSI) {
            // ESC starts a new escape sequence: 0x1B.
            if (received_byte == TERMINAL_ESCAPE_CHARACTER) {
                reset_decoder(decoder);
                decoder->state = CONTROL_DECODER_STATE_ESCAPE;
            } else {
                process_csi_byte(decoder, received_byte);
            }
        }
    }
}

// Process bytes that are not part of an ESC sequence.
static void process_non_esc_byte(control_decoder_t * decoder, uint8_t data) {
    if (data == TERMINAL_BS_CHARACTER || data == TERMINAL_DEL_CHARACTER) {
        decoder->handler(CONTROL_DECODER_BACKSPACE, 0);
        return;
    }

    decoder->handler(CONTROL_DECODER_DATA, data);
}

// Parse CSI parameters and dispatch only the supported key sequences.
static void process_csi_byte(control_decoder_t * decoder, uint8_t byte) {
    // Check whether the received character is a decimal digit.
    if (isdigit((unsigned char)byte)) {
        decoder->parameter_present = true;

        // Append the received decimal digit to the parameter.
        uint32_t parameter =
            (uint32_t)decoder->parameter * 10 + byte - '0';

        if (parameter > TERMINAL_CSI_PARAMETER_MAX_VALUE) {
            decoder->parameter_invalid = true;
        } else decoder->parameter = parameter;
    // Check whether the received character is a CSI final byte.
    } else if (isprint((unsigned char)byte) && TERMINAL_CSI_FINAL_BYTE_RANGE(byte)) {
        LOG_INFO("USB CSI: parameter=%u present=%u invalid=%u final=0x%02X",
            (unsigned int)decoder->parameter,
            (unsigned int)decoder->parameter_present,
            (unsigned int)decoder->parameter_invalid,
            (unsigned int)byte);
        if (!decoder->parameter_invalid) report_csi_event(decoder, byte);
        reset_decoder(decoder);
    // Unsupported CSI byte, including ';' (multiple parameters are not supported).
    } else decoder->parameter_invalid = true;
}

// Translate supported CSI final bytes into editor events.
static void report_csi_event(control_decoder_t * decoder, uint8_t final_byte) {
    switch (final_byte) {
        case TERMINAL_CSI_CURSOR_UP:
            decoder->handler(CONTROL_DECODER_UP, 0); break;
        case TERMINAL_CSI_CURSOR_DOWN:
            decoder->handler(CONTROL_DECODER_DOWN, 0); break;
        case TERMINAL_CSI_CURSOR_FORWARD:
            decoder->handler(CONTROL_DECODER_RIGHT, 0); break;
        case TERMINAL_CSI_CURSOR_BACKWARD:
            decoder->handler(CONTROL_DECODER_LEFT, 0); break;
        case TERMINAL_CSI_CURSOR_HOME:
            decoder->handler(CONTROL_DECODER_HOME, 0); break;
        case TERMINAL_CSI_CURSOR_END:
            decoder->handler(CONTROL_DECODER_END, 0); break;
        case TERMINAL_CSI_DELETE_FINAL_BYTE:
            switch (decoder->parameter) {
                case TERMINAL_CSI_INSERT_PARAMETER: break; // INSERT is not supported.
                case TERMINAL_CSI_DELETE_PARAMETER: decoder->handler(CONTROL_DECODER_DELETE, 0); break;
                default: break;
            } break;
        default: break;
    }
}
