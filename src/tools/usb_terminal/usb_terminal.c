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
static bool m_line_invalid;
static usb_terminal_line_handler_t m_line_handler;
static eol_detector_t m_eol_detector;

// Internal function declarations.
static void receive(uint8_t const * data, size_t size);
static void process_detected_data(
    eol_detector_result_t result,
    uint8_t const * data,
    size_t size);
static void echo_data(uint8_t const * data, size_t size);
static void append_data(uint8_t const * data, size_t size);
static void complete_line(void);

bool usb_terminal_init(usb_terminal_line_handler_t line_handler, char const * line_ending) {
    if (line_handler == NULL || line_ending == NULL) return false;
    if (!eol_detector_init(&m_eol_detector, line_ending, process_detected_data)) return false;

    m_line_handler = line_handler;
    m_line_size = 0;
    m_line_too_long = false;
    m_line_invalid = false;

    return usb_port_init(receive);
}

// Handle data received from the USB port.
static void receive(uint8_t const * data, size_t size) {
    eol_detector_process(&m_eol_detector, data, size);
}

// Process data reported by the EOL detector.
static void process_detected_data(
    eol_detector_result_t result,
    uint8_t const * data,
    size_t size) {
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

// Send data to the terminal echo.
static void echo_data(uint8_t const * data, size_t size) {
    if (size > 0) usb_terminal_write(data, size);
}

// Append received bytes to the current line, marking it invalid or too long when necessary.
static void append_data(uint8_t const * data, size_t size) {
    if (m_line_too_long || m_line_invalid) return;

    // Reserve space for the terminating null character.
    size_t available = USB_TERMINAL_BUFFER_SIZE - 1 - m_line_size;

    // Reject a null byte if it occurs before the line exceeds the buffer.
    uint8_t const * null_byte = memchr(data, '\0', size);
    if (null_byte != NULL && (size_t)(null_byte - data) <= available) {
        m_line_invalid = true;
        return;
    }

    size_t copy_size = size < available ? size : available;

    // Copy only when there are bytes to append.
    if (copy_size > 0) {
        memcpy(&m_line[m_line_size], data, copy_size);
        m_line_size += copy_size;
    }

    // Stop accumulating data when the current line exceeds the buffer capacity.
    if (copy_size < size) m_line_too_long = true;
}

// Complete the current line and report its result to the registered handler.
static void complete_line(void) {
    usb_terminal_line_result_t result;
    char const * line;

    // Select the callback result and line pointer based on the line state.
    if (m_line_invalid) {
        result = USB_TERMINAL_LINE_INVALID;
        line = NULL;
    } else if (m_line_too_long) {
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
    m_line_invalid = false;
    m_line_handler(result, line);
}

bool usb_terminal_write(uint8_t const * data, size_t size) {
    return usb_port_write(data, size);
}
