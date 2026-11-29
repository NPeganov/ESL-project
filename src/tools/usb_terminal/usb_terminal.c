#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "hardware/usb_port/usb_port.h"

#include "usb_terminal.h"

#define USB_TERMINAL_BUFFER_SIZE 512

static char m_line[USB_TERMINAL_BUFFER_SIZE];
static size_t m_line_size;
static bool m_line_too_long;
static bool m_pending_cr;
static usb_terminal_line_ending_t m_line_ending;
static usb_terminal_line_handler_t m_line_handler;

// Internal function declarations.
static void receive(uint8_t const * data, size_t size); // Handle data received from the USB port.

bool usb_terminal_init(usb_terminal_line_handler_t line_handler, usb_terminal_line_ending_t line_ending) {
    if (line_handler == NULL) return false;
    if (line_ending != USB_TERMINAL_EOL_CR
        && line_ending != USB_TERMINAL_EOL_LF
        && line_ending != USB_TERMINAL_EOL_CRLF)
        return false;

    m_line_handler = line_handler;
    m_line_ending = line_ending;
    m_line_size = 0;
    m_line_too_long = false;
    m_pending_cr = false;

    return usb_port_init(receive);
}

// Echo received data and append it to the current line.
static void process_data(uint8_t const * data, size_t size) {
    if (size == 0) return;

    usb_terminal_write(data, size);
    append_data(data, size);
}

// Append received bytes to the current line, marking it too long if they do not fit.
static void append_data(uint8_t const * data, size_t size) {
    if (!m_line_too_long) {
        // Reserve space for the terminating null character.
        size_t available = USB_TERMINAL_BUFFER_SIZE - 1 - m_line_size;
        size_t copy_size = size < available ? size : available;

        // Avoid calling memcpy() when there is no data to copy.
        if (copy_size > 0) {
            memcpy(&m_line[m_line_size], data, copy_size);
            m_line_size += copy_size;
        }

        if (copy_size < size) m_line_too_long = true;
    }
}

// Complete the current line and report its result to the registered handler.
static void complete_line(void) {
    if (m_line_too_long) {
        // Discard the oversized line and report that it exceeded the buffer capacity.
        m_line_size = 0;
        m_line_too_long = false;
        m_line_handler(USB_TERMINAL_LINE_TOO_LONG, NULL);
    } else {
        // Terminate the buffered data and report the completed line.
        m_line[m_line_size] = '\0';
        m_line_size = 0;
        m_line_handler(USB_TERMINAL_LINE_OK, m_line);
    }
}

// Separate line contents from line endings in the received byte stream.
static void receive(uint8_t const * data, size_t size) {
    size_t start = 0;

    while (start < size) {
        if (m_line_ending == USB_TERMINAL_EOL_CRLF) {
            if (m_pending_cr) {
                if (data[start] == '\n') {
                    usb_terminal_write((uint8_t const *)"\\r\\n", 2);
                    m_pending_cr = false;
                    complete_line();
                    start++;
                    continue;
                }

                process_data((uint8_t const *)"\\r", 1);
                m_pending_cr = false;
            }

            size_t end = start;

            while (end < size && data[end] != '\r')
                end++;

            process_data(&data[start], end - start);

            if (end == size) return;
            if (end + 1 == size) {
                m_pending_cr = true;
                return;
            }

            if (data[end + 1] == '\n') {
                usb_terminal_write((uint8_t const *)"\\r\\n", 2);
                complete_line();
                start = end + 2;
            } else {
                process_data(&data[end], 1);
                start = end + 1;
            }
        } else {
            uint8_t eol = m_line_ending == USB_TERMINAL_EOL_CR ? '\r' : '\n';
            size_t end = start;

            while (end < size && data[end] != eol)
                end++;

            process_data(&data[start], end - start);

            if (end == size) return;

            usb_terminal_write((uint8_t const *)"\\r\\n", 2);
            complete_line();
            start = end + 1;
        }
    }
}

bool usb_terminal_write(uint8_t const * data, size_t size) {
    return usb_port_write(data, size);
}
