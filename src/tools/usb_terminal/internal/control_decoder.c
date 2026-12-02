#include <ctype.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "control_decoder.h"
#include "terminal_escape.h"

typedef enum {
    CONTROL_DECODER_STATE_NORMAL,
    CONTROL_DECODER_STATE_ESCAPE,
    CONTROL_DECODER_STATE_CSI
} control_decoder_state_t;

// Internal function declarations.
static void process_non_esc_byte(control_decoder_t * processor, uint8_t data);
static void process_csi_byte(control_decoder_t * processor, uint8_t byte);
static void report_csi_event(control_decoder_t * processor, uint8_t final_byte);

// Reset the parser to its ordinary input state.
static void reset_parser(control_decoder_t * processor) {
    processor->state = CONTROL_DECODER_STATE_NORMAL;
    processor->parameter = 0;
    processor->parameter_present = false;
    processor->parameter_invalid = false;
}

// Initializes the parser and registers the event handler.
bool control_decoder_init(
    control_decoder_t * processor,
    control_decoder_handler_t handler) {
    if (processor == NULL || handler == NULL) return false;

    processor->handler = handler;
    reset_parser(processor);

    return true;
}

// Process raw input while retaining incomplete escape sequences between calls.
void control_decoder_process(control_decoder_t * processor, uint8_t const * data, size_t size) {
    if (processor == NULL || processor->handler == NULL || data == NULL) return;

    for (size_t i = 0; i < size; i++) {
        uint8_t received_byte = data[i];

        // Normal input: e.g. 'a' (0x61).
        if (processor->state == CONTROL_DECODER_STATE_NORMAL) {
            // ESC starts an escape sequence: 0x1B.
            if (received_byte == TERMINAL_ESCAPE_CHARACTER) {
                processor->state = CONTROL_DECODER_STATE_ESCAPE;
            // Any other byte is ordinary input: e.g. 'a' (0x61).
            } else process_non_esc_byte(processor, received_byte);
        // After ESC, '[' (0x5B) starts a CSI sequence.
        } else if (processor->state == CONTROL_DECODER_STATE_ESCAPE) {
            if (received_byte == TERMINAL_CSI_SEQUENCE_START) {
                processor->state = CONTROL_DECODER_STATE_CSI;
                processor->parameter = 0;
                processor->parameter_present = false;
                processor->parameter_invalid = false;
            // A second ESC keeps the parser in the escape state: 0x1B.
            } else if (received_byte == TERMINAL_ESCAPE_CHARACTER) {
                processor->state = CONTROL_DECODER_STATE_ESCAPE;
            // Any other byte cancels the escape sequence and is ordinary input: e.g. 'a' (0x61).
            } else {
                reset_parser(processor);
                process_non_esc_byte(processor, received_byte);
            }
        // CSI processing: e.g. 'D' (0x44) in ESC [ D.
        } else process_csi_byte(processor, received_byte);
    }
}

// Process bytes that are not part of an ESC sequence.
static void process_non_esc_byte(control_decoder_t * processor, uint8_t data) {
    if (data == TERMINAL_BS_CHARACTER || data == TERMINAL_DEL_CHARACTER) {
        processor->handler(CONTROL_DECODER_BACKSPACE, 0);
        return;
    }

    processor->handler(CONTROL_DECODER_DATA, data);
}

// Parse CSI parameters and dispatch only the supported key sequences.
static void process_csi_byte(control_decoder_t * processor, uint8_t byte) {
    // ESC restarts escape-sequence processing: 0x1B.
    if (byte == TERMINAL_ESCAPE_CHARACTER) {
        processor->state = CONTROL_DECODER_STATE_ESCAPE;
    // Check whether the received character is a decimal digit.
    } else if (isdigit((unsigned char)byte)) {
        processor->parameter_present = true;

        // Append the received decimal digit to the parameter.
        uint32_t parameter =
            (uint32_t)processor->parameter * 10 + byte - '0';

        if (parameter > TERMINAL_CSI_PARAMETER_MAX_VALUE) {
            processor->parameter_invalid = true;
        } else processor->parameter = parameter;
    // Check whether the received character is a CSI final byte.
    } else if (isprint((unsigned char)byte) && TERMINAL_CSI_FINAL_BYTE_RANGE(byte)) {
        report_csi_event(processor, byte);
        reset_parser(processor);
    // Unsupported CSI byte, including ';' (multiple parameters are not supported).
    } else processor->parameter_invalid = true;
}

// Translate supported CSI final bytes into editor events.
static void report_csi_event(control_decoder_t * processor, uint8_t final_byte) {
    if (processor->parameter_invalid) return;

    switch (final_byte) {
        case TERMINAL_CSI_CURSOR_UP:
            processor->handler(CONTROL_DECODER_UP, 0); break;
        case TERMINAL_CSI_CURSOR_DOWN:
            processor->handler(CONTROL_DECODER_DOWN, 0); break;
        case TERMINAL_CSI_CURSOR_FORWARD:
            processor->handler(CONTROL_DECODER_RIGHT, 0); break;
        case TERMINAL_CSI_CURSOR_BACKWARD:
            processor->handler(CONTROL_DECODER_LEFT, 0); break;
        case TERMINAL_CSI_CURSOR_HOME:
            processor->handler(CONTROL_DECODER_HOME, 0); break;
        case TERMINAL_CSI_CURSOR_END:
            processor->handler(CONTROL_DECODER_END, 0); break;
        case TERMINAL_CSI_DELETE_FINAL_BYTE:
            switch (processor->parameter) {
                case TERMINAL_CSI_INSERT_PARAMETER: break; // INSERT is not supported.
                case TERMINAL_CSI_DELETE_PARAMETER: processor->handler(CONTROL_DECODER_DELETE, 0); break;
                default: break;
            } break;
        default: break;
    }
}
