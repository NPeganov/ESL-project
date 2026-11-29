#ifndef _CLI_INPUT_H_
#define _CLI_INPUT_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Called when a complete input line is received.
typedef void (*cli_input_line_handler_t)(char const * line);

// Initializes line input and the underlying USB port.
// The USB stack must be initialized, and USB event processing must not have started.
bool cli_input_init(cli_input_line_handler_t line_handler);

// Sends data through the underlying USB port.
void cli_input_write(uint8_t const * data, size_t size);

#endif
