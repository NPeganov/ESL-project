#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "input_processor.h"

typedef enum {
    INPUT_STATE_NORMAL,
    INPUT_STATE_ESCAPE,
    INPUT_STATE_CSI
} input_state_t;

// Internal function declarations.
static void process_normal_byte(input_processor_t * processor, uint8_t data);
static void process_csi_byte(input_processor_t * processor, uint8_t data);
static void report_csi_event(input_processor_t * processor, uint8_t final_byte);

// Reset the parser to its ordinary input state.
static void reset_parser(input_processor_t * processor) {
    processor->state = INPUT_STATE_NORMAL;
    processor->parameter = 0;
    processor->parameter_present = false;
    processor->parameter_invalid = false;
}

// Initializes the parser and registers the event handler.
bool input_processor_init(
    input_processor_t * processor,
    input_processor_handler_t handler) {
    if (processor == NULL || handler == NULL) return false;

    processor->handler = handler;
    reset_parser(processor);

    return true;
}

// Process raw input while retaining incomplete escape sequences between calls.
void input_processor_process(
    input_processor_t * processor,
    uint8_t const * data,
    size_t size) {
    if (processor == NULL || processor->handler == NULL || data == NULL) return;

    for (size_t i = 0; i < size; i++) {
        uint8_t received_byte = data[i];

        if (processor->state == INPUT_STATE_NORMAL) {
            if (received_byte == 0x1B) {
                processor->state = INPUT_STATE_ESCAPE;
                continue;
            }

            process_normal_byte(processor, received_byte);
            continue;
        }

        if (processor->state == INPUT_STATE_ESCAPE) {
            if (received_byte == '[') {
                processor->state = INPUT_STATE_CSI;
                processor->parameter = 0;
                processor->parameter_present = false;
                processor->parameter_invalid = false;
            } else if (received_byte == 0x1B) {
                processor->state = INPUT_STATE_ESCAPE;
            } else {
                reset_parser(processor);
                process_normal_byte(processor, received_byte);
            }
            continue;
        }

        process_csi_byte(processor, received_byte);
    }
}

// Report ordinary bytes and the two supported backspace encodings.
static void process_normal_byte(input_processor_t * processor, uint8_t data) {
    if (data == 0x08 || data == 0x7F) {
        processor->handler(INPUT_PROCESSOR_BACKSPACE, 0);
        return;
    }

    processor->handler(INPUT_PROCESSOR_DATA, data);
}

// Parse CSI parameters and dispatch only the supported key sequences.
static void process_csi_byte(input_processor_t * processor, uint8_t data) {
    if (data == 0x1B) {
        processor->state = INPUT_STATE_ESCAPE;
        return;
    }

    if (data >= '0' && data <= '9') {
        processor->parameter_present = true;
        if (processor->parameter > 99) {
            processor->parameter_invalid = true;
            return;
        }

        processor->parameter = processor->parameter * 10 + data - '0';
        if (processor->parameter > 999) processor->parameter_invalid = true;
        return;
    }

    if (data == ';') {
        processor->parameter_invalid = true;
        return;
    }

    if (data >= 0x40 && data <= 0x7E) {
        report_csi_event(processor, data);
        reset_parser(processor);
        return;
    }

    // Ignore unsupported intermediate bytes until the sequence is complete.
    processor->parameter_invalid = true;
}

// Translate supported CSI final bytes into editor events.
static void report_csi_event(input_processor_t * processor, uint8_t final_byte) {
    if (processor->parameter_invalid) return;

    if (!processor->parameter_present) {
        switch (final_byte) {
            case 'A':
                processor->handler(INPUT_PROCESSOR_UP, 0);
                break;
            case 'B':
                processor->handler(INPUT_PROCESSOR_DOWN, 0);
                break;
            case 'C':
                processor->handler(INPUT_PROCESSOR_RIGHT, 0);
                break;
            case 'D':
                processor->handler(INPUT_PROCESSOR_LEFT, 0);
                break;
            case 'H':
                processor->handler(INPUT_PROCESSOR_HOME, 0);
                break;
            case 'F':
                processor->handler(INPUT_PROCESSOR_END, 0);
                break;
            default:
                break;
        }
        return;
    }

    if (final_byte == '~' && processor->parameter == 3)
        processor->handler(INPUT_PROCESSOR_DELETE, 0);
}
