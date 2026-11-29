#ifndef _USB_TERMINAL_H_
#define _USB_TERMINAL_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Called when a complete input line is received.
typedef void (*usb_terminal_line_handler_t)(char const * line);

// Initializes line input and the underlying USB port.
// The USB stack must be initialized, and USB event processing must not have started.
bool usb_terminal_init(usb_terminal_line_handler_t line_handler);

// Sends data through the underlying USB port.
void usb_terminal_write(uint8_t const * data, size_t size);

#endif
