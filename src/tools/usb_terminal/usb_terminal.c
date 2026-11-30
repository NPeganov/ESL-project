#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "hardware/usb_port/usb_port.h"

#include "internal/eol_detector.h"

#include "usb_terminal.h"

#define USB_TERMINAL_BUFFER_SIZE 512

static char m_line[USB_TERMINAL_BUFFER_SIZE];
static size_t m_line_size;
static bool m_line_too_long;
static usb_terminal_line_handler_t m_line_handler;
static eol_detector_t m_eol_detector;

// Internal function declarations.
static void receive(uint8_t const * data, size_t size); // Handle data received from the USB port.
static void process_detected_data(
    eol_detector_result_t result,
    uint8_t const * data,
    size_t size
); // Process data reported by the EOL detector.

bool usb_terminal_init(usb_terminal_line_handler_t line_handler, char const * line_ending) {
    if (line_handler == NULL || line_ending == NULL) return false;
    if (strcmp(line_ending, USB_TERMINAL_EOL_CR) != 0
        && strcmp(line_ending, USB_TERMINAL_EOL_LF) != 0
        && strcmp(line_ending, USB_TERMINAL_EOL_CRLF) != 0)
        return false;

    if (!eol_detector_init(&m_eol_detector, line_ending, process_detected_data)) return false;

    m_line_handler = line_handler;
    m_line_size = 0;
    m_line_too_long = false;

    return usb_port_init(receive);
}

// Append received bytes to the current line, marking it too long if they do not fit.
static void append_data(uint8_t const * data, size_t size) {
    if (m_line_too_long) return;

    // Reserve space for the terminating null character.
    size_t available = USB_TERMINAL_BUFFER_SIZE - 1 - m_line_size;
    size_t copy_size = size < available ? size : available;

    // Copy only when there are bytes to append.
    if (copy_size > 0) {
        memcpy(&m_line[m_line_size], data, copy_size);
        m_line_size += copy_size;
    }

    // Stop accumulating data when the current line exceeds the buffer capacity.
    if (copy_size < size) m_line_too_long = true;
}

// Send data to the terminal echo.
static void echo_data(uint8_t const * data, size_t size) {
    if (size > 0) usb_terminal_write(data, size);
}

// Complete the current line and report its result to the registered handler.
static void complete_line(void) {
    usb_terminal_line_result_t result;
    char const * line;

    // Select the callback result and line pointer based on the buffer state.
    if (m_line_too_long) {
        result = USB_TERMINAL_LINE_TOO_LONG;
        line = NULL;
    } else {
        m_line[m_line_size] = '\0';
        result = USB_TERMINAL_LINE_OK;
        line = m_line;
    }

    // Reset the line state before invoking the callback.
    m_line_size = 0;
    m_line_too_long = false;
    m_line_handler(result, line);
}

// Process data reported by the EOL detector.
static void process_detected_data(
    eol_detector_result_t result,
    uint8_t const * data,
    size_t size
) {
    // Echo ordinary data and append it to the current line.
    if (result == EOL_DETECTOR_DATA) {
        echo_data(data, size);
        append_data(data, size);
        return;
    }

    // Normalize every recognized line ending to CRLF in the terminal echo.
    echo_data((uint8_t const *)USB_TERMINAL_EOL_CRLF, sizeof(USB_TERMINAL_EOL_CRLF) - 1);
    complete_line();
}

// Handle data received from the USB port.
static void receive(uint8_t const * data, size_t size) {
    eol_detector_process(&m_eol_detector, data, size);
}

bool usb_terminal_write(uint8_t const * data, size_t size) {
    return usb_port_write(data, size);
}
