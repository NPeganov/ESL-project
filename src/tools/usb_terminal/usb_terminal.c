#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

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
static void usb_terminal_receive(uint8_t const * data, size_t size); // Handle data received from the USB port.

bool usb_terminal_init(
    usb_terminal_line_handler_t line_handler,
    usb_terminal_line_ending_t line_ending
) {
    if (line_handler == NULL) return false;
    if (line_ending != USB_TERMINAL_LINE_ENDING_CR
        && line_ending != USB_TERMINAL_LINE_ENDING_LF
        && line_ending != USB_TERMINAL_LINE_ENDING_CRLF)
        return false;

    m_line_handler = line_handler;
    m_line_ending = line_ending;
    m_line_size = 0;
    m_line_too_long = false;
    m_pending_cr = false;

    return usb_port_init(usb_terminal_receive);
}

static void usb_terminal_append_byte(uint8_t byte) {
    if (m_line_too_long) return;

    if (m_line_size < USB_TERMINAL_BUFFER_SIZE - 1)
        m_line[m_line_size++] = (char)byte;
    else
        m_line_too_long = true;
}

static void usb_terminal_complete_line(void) {
    if (m_line_too_long) {
        m_line_size = 0;
        m_line_too_long = false;
        m_line_handler(USB_TERMINAL_LINE_TOO_LONG, NULL);
        return;
    }

    m_line[m_line_size] = '\0';
    m_line_size = 0;
    m_line_handler(USB_TERMINAL_LINE_OK, m_line);
}

static void usb_terminal_receive_byte(uint8_t byte) {
    if (m_line_ending == USB_TERMINAL_LINE_ENDING_CRLF) {
        if (m_pending_cr) {
            if (byte == '\n') {
                usb_terminal_write((uint8_t const *)"\r\n", 2);
                m_pending_cr = false;
                usb_terminal_complete_line();
                return;
            }

            usb_terminal_write((uint8_t const *)"\r", 1);
            usb_terminal_append_byte('\r');
            m_pending_cr = false;
        }

        if (byte == '\r') {
            m_pending_cr = true;
            return;
        }

        usb_terminal_write(&byte, 1);
        usb_terminal_append_byte(byte);
        return;
    }

    if ((m_line_ending == USB_TERMINAL_LINE_ENDING_CR && byte == '\r')
        || (m_line_ending == USB_TERMINAL_LINE_ENDING_LF && byte == '\n')) {
        usb_terminal_write((uint8_t const *)"\r\n", 2);
        usb_terminal_complete_line();
        return;
    }

    usb_terminal_write(&byte, 1);
    usb_terminal_append_byte(byte);
}

static void usb_terminal_receive(uint8_t const * data, size_t size) {
    for (size_t i = 0; i < size; i++)
        usb_terminal_receive_byte(data[i]);
}

bool usb_terminal_write(uint8_t const * data, size_t size) {
    return usb_port_write(data, size);
}
