#ifndef _CONTROL_DECODER_H_
#define _CONTROL_DECODER_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    CONTROL_DECODER_DATA,
    CONTROL_DECODER_BACKSPACE,
    CONTROL_DECODER_DELETE,
    CONTROL_DECODER_LEFT,
    CONTROL_DECODER_RIGHT,
    CONTROL_DECODER_UP,
    CONTROL_DECODER_DOWN,
    CONTROL_DECODER_HOME,
    CONTROL_DECODER_END
} control_decoder_event_t;

// Receives one ordinary byte or one recognized key event.
typedef void (*control_decoder_handler_t)(
    control_decoder_event_t event,
    uint8_t data);

typedef struct {
    uint8_t state;
    uint16_t parameter;
    bool parameter_present;
    bool parameter_invalid;
    control_decoder_handler_t handler;
} control_decoder_t;

// Initializes the control decoder and registers its event handler.
bool control_decoder_init(
    control_decoder_t * processor,
    control_decoder_handler_t handler);

// Processes raw input bytes, preserving escape-sequence state between calls.
void control_decoder_process(
    control_decoder_t * processor,
    uint8_t const * data,
    size_t size);

#endif
