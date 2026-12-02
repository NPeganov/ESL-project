#ifndef _USB_TERMINAL_H_
#define _USB_TERMINAL_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define USB_TERMINAL_EOL_CR   "\r"
#define USB_TERMINAL_EOL_LF   "\n"
#define USB_TERMINAL_EOL_CRLF "\r\n"

typedef enum {
    USB_TERMINAL_LINE_OK,
    USB_TERMINAL_LINE_TOO_LONG,
    USB_TERMINAL_LINE_INVALID
} usb_terminal_line_result_t;

// Called when an input line is completed.
// The line is valid only during the callback and is NULL if it was too long or invalid.
// Input lines containing a null byte are reported as invalid.
typedef void (*usb_terminal_line_handler_t)(
    usb_terminal_line_result_t result,
    char const * line);

// Initializes line input and the underlying USB port.
// The USB stack is initialized by the USB port when the logger is not responsible for it.
// The line ending must be non-empty, up to four bytes long, and contain no null bytes.
bool usb_terminal_init(
    usb_terminal_line_handler_t line_handler,
    char const * line_ending);

// Processes pending USB events through the underlying USB port.
void usb_terminal_process(void);

// Sends data through the underlying USB port.
// Returns true if the entire data block was queued successfully.
bool usb_terminal_write(uint8_t const * data, size_t size);

#endif
