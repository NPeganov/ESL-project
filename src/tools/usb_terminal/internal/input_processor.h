#ifndef _INPUT_PROCESSOR_H_
#define _INPUT_PROCESSOR_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    INPUT_PROCESSOR_DATA,
    INPUT_PROCESSOR_BACKSPACE,
    INPUT_PROCESSOR_DELETE,
    INPUT_PROCESSOR_LEFT,
    INPUT_PROCESSOR_RIGHT,
    INPUT_PROCESSOR_UP,
    INPUT_PROCESSOR_DOWN,
    INPUT_PROCESSOR_HOME,
    INPUT_PROCESSOR_END
} input_processor_event_t;

// Receives one ordinary byte or one recognized key event.
typedef void (*input_processor_handler_t)(
    input_processor_event_t event,
    uint8_t data);

typedef struct {
    uint8_t state;
    uint16_t parameter;
    bool parameter_present;
    bool parameter_invalid;
    input_processor_handler_t handler;
} input_processor_t;

// Initializes the input parser and registers its event handler.
bool input_processor_init(
    input_processor_t * processor,
    input_processor_handler_t handler);

// Processes raw input bytes, preserving escape-sequence state between calls.
void input_processor_process(
    input_processor_t * processor,
    uint8_t const * data,
    size_t size);

#endif
