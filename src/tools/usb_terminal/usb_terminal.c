#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "hardware/usb_port/usb_port.h"

#include "internal/eol_detector.h"

#include "usb_terminal.h"

#define USB_TERMINAL_BUFFER_SIZE 512

static char m_line[USB_TERMINAL_BUFFER_SIZE];
static size_t m_line_size;
static usb_terminal_line_result_t m_line_error;
static usb_terminal_line_handler_t m_line_handler;
static eol_detector_t m_eol_detector;

// Internal function declarations.
static void receive(uint8_t const * data, size_t size);
static void process_detected_data(eol_detector_result_t result, uint8_t const * data, size_t size);
static void echo_data(uint8_t const * data, size_t size);
static void append_data(uint8_t const * data, size_t size);
static void complete_line(void);

bool usb_terminal_init(usb_terminal_line_handler_t line_handler, char const * line_ending) {
    if (line_handler == NULL || line_ending == NULL) return false;
    if (!eol_detector_init(&m_eol_detector, line_ending, process_detected_data)) return false;

    m_line_handler = line_handler;
    m_line_size = 0;
    m_line_error = USB_TERMINAL_LINE_OK;

    return usb_port_init(receive);
}

// Process pending USB events through the underlying USB port.
void usb_terminal_process(void) {
    usb_port_process();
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

// Append received bytes to the current line, stopping at the first error.
static void append_data(uint8_t const * data, size_t size) {
    if (m_line_error != USB_TERMINAL_LINE_OK) return;

    // Check each byte before appending it to the line.
    for (size_t i = 0; i < size; i++) {
        if (data[i] == '\0') {
            m_line_error = USB_TERMINAL_LINE_INVALID;
            return;
        }

        if (m_line_size >= USB_TERMINAL_BUFFER_SIZE - 1) {
            m_line_error = USB_TERMINAL_LINE_TOO_LONG;
            return;
        }

        m_line[m_line_size++] = data[i];
    }
}

// Complete the current line and report its result to the registered handler.
static void complete_line(void) {
    usb_terminal_line_result_t result = m_line_error;
    char const * line = NULL;

    // Add the string terminator only when the line is valid.
    if (result == USB_TERMINAL_LINE_OK) {
        m_line[m_line_size] = '\0';
        line = m_line;
    }

    // Reset the line state before invoking the callback.
    m_line_size = 0;
    m_line_error = USB_TERMINAL_LINE_OK;
    m_line_handler(result, line);
}

bool usb_terminal_write(uint8_t const * data, size_t size) {
    return usb_port_write(data, size);
}
