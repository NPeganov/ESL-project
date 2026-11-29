#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "hardware/usb_port/usb_port.h"

#include "usb_terminal.h"

#define USB_TERMINAL_BUFFER_SIZE 512

typedef enum {
    EOL_SEARCH_NOT_FOUND,
    EOL_SEARCH_FOUND,
    EOL_SEARCH_INCOMPLETE
} eol_search_result_t;

static char m_line[USB_TERMINAL_BUFFER_SIZE];
static size_t m_line_size;
static bool m_line_too_long;
static bool m_pending_cr;
static uint8_t const * m_eol;
static size_t m_eol_size;
static uint8_t const * m_echo_eol;
static size_t m_echo_eol_size;
static usb_terminal_line_handler_t m_line_handler;

// Internal function declarations.
static void receive(uint8_t const * data, size_t size); // Handle data received from the USB port.
static eol_search_result_t find_eol(
    uint8_t const * data,
    size_t size,
    size_t * eol_position
); // Find a complete or partial line ending in the received data.

bool usb_terminal_init(usb_terminal_line_handler_t line_handler, char const * line_ending) {
    if (line_handler == NULL || line_ending == NULL) return false;
    if (strcmp(line_ending, USB_TERMINAL_EOL_CR) != 0
        && strcmp(line_ending, USB_TERMINAL_EOL_LF) != 0
        && strcmp(line_ending, USB_TERMINAL_EOL_CRLF) != 0)
        return false;

    m_line_handler = line_handler;
    m_eol = (uint8_t const *)line_ending;
    m_eol_size = strlen(line_ending);

    m_echo_eol = (uint8_t const *)USB_TERMINAL_EOL_CRLF;
    m_echo_eol_size = sizeof(USB_TERMINAL_EOL_CRLF) - 1;

    m_line_size = 0;
    m_line_too_long = false;
    m_pending_cr = false;

    return usb_port_init(receive);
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

// Send data to the terminal echo.
static void echo_data(uint8_t const * data, size_t size) {
    if (size > 0) usb_terminal_write(data, size);
}

// Echo received data and append it to the current line.
static void process_data(uint8_t const * data, size_t size) {
    if (size == 0) return;

    echo_data(data, size);
    append_data(data, size);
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

// Find a complete line ending or a partial line ending at the end of the data block.
static eol_search_result_t find_eol(
    uint8_t const * data,
    size_t size,
    size_t * eol_position
) {
    if (size >= m_eol_size) {
        for (size_t i = 0; i <= size - m_eol_size; i++) {
            if (memcmp(&data[i], m_eol, m_eol_size) == 0) {
                *eol_position = i;
                return EOL_SEARCH_FOUND;
            }
        }
    }

    size_t max_prefix_size = size < m_eol_size - 1 ? size : m_eol_size - 1;

    for (size_t prefix_size = max_prefix_size; prefix_size > 0; prefix_size--) {
        if (memcmp(&data[size - prefix_size], m_eol, prefix_size) == 0) {
            *eol_position = size - prefix_size;
            return EOL_SEARCH_INCOMPLETE;
        }
    }

    return EOL_SEARCH_NOT_FOUND;
}

// Separate line contents from line endings in the received byte stream.
static void receive(uint8_t const * data, size_t size) {
    size_t start = 0;

    while (start < size) {
        if (m_pending_cr) {
            if (data[start] == m_eol[1]) {
                echo_data(m_echo_eol, m_echo_eol_size);
                m_pending_cr = false;
                complete_line();
                start++;
                continue;
            }

            process_data(m_eol, 1);
            m_pending_cr = false;
        }

        size_t eol_position = 0;
        eol_search_result_t result = find_eol(&data[start], size - start, &eol_position);

        if (result == EOL_SEARCH_FOUND) {
            process_data(&data[start], eol_position);
            echo_data(m_echo_eol, m_echo_eol_size);
            complete_line();
            start += eol_position + m_eol_size;
        } else if (result == EOL_SEARCH_INCOMPLETE) {
            process_data(&data[start], eol_position);
            m_pending_cr = true;
            return;
        } else {
            process_data(&data[start], size - start);
            return;
        }
    }
}

bool usb_terminal_write(uint8_t const * data, size_t size) {
    return usb_port_write(data, size);
}
