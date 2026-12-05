#ifndef _CONTROL_DECODER_H_
#define _CONTROL_DECODER_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    CONTROL_DATA,
    CONTROL_BACKSPACE,
    CONTROL_DELETE,
    CONTROL_LEFT,
    CONTROL_RIGHT,
    CONTROL_UP,
    CONTROL_DOWN,
    CONTROL_HOME,
    CONTROL_END
} control_decoder_event_t;

// Receives ordinary data blocks or individual recognized key events.
typedef void (*control_decoder_handler_t)(
    control_decoder_event_t event,
    uint8_t const * data,
    size_t size);

typedef struct {
    uint8_t state;
    uint16_t parameter;
    bool parameter_invalid;
    control_decoder_handler_t input_handler;
} control_decoder_t;

// Initializes the control decoder and registers its input handler.
bool control_decoder_init(
    control_decoder_t * decoder,
    control_decoder_handler_t input_handler);

// Processes raw input bytes, preserving escape-sequence state between calls.
void control_decoder_parse(
    control_decoder_t * decoder,
    uint8_t const * data,
    size_t size);

#endif
