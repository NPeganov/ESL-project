#ifndef _USB_TERMINAL_H_
#define _USB_TERMINAL_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    USB_TERMINAL_LINE_ENDING_CR,
    USB_TERMINAL_LINE_ENDING_LF,
    USB_TERMINAL_LINE_ENDING_CRLF
} usb_terminal_line_ending_t;

typedef enum {
    USB_TERMINAL_LINE_OK,
    USB_TERMINAL_LINE_TOO_LONG
} usb_terminal_line_result_t;

// Called when an input line is completed.
// The line is valid only during the callback and is NULL if it was too long.
typedef void (*usb_terminal_line_handler_t)(
    usb_terminal_line_result_t result,
    char const * line
);

// Initializes line input and the underlying USB port.
// The USB stack must be initialized, and USB event processing must not have started.
bool usb_terminal_init(
    usb_terminal_line_handler_t line_handler,
    usb_terminal_line_ending_t line_ending
);

// Sends data through the underlying USB port.
// Returns true if the entire data block was queued successfully.
bool usb_terminal_write(uint8_t const * data, size_t size);

#endif
