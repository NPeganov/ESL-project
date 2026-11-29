#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "hardware/usb_port/usb_port.h"

#include "usb_terminal.h"

#define USB_TERMINAL_BUFFER_SIZE 64

static char m_line[USB_TERMINAL_BUFFER_SIZE];
static size_t m_line_size;
static bool m_ignore_lf;
static usb_terminal_line_handler_t m_line_handler;

// Internal function declarations.
static void usb_terminal_receive(uint8_t const * data, size_t size); // Handle data received from the USB port.

bool usb_terminal_init(usb_terminal_line_handler_t line_handler) {
    if (line_handler == NULL) return false;

    m_line_handler = line_handler;
    m_line_size = 0;
    m_ignore_lf = false;

    return usb_port_init(usb_terminal_receive);
}

static void usb_terminal_receive_byte(uint8_t byte) {
    if (byte == '\r' || byte == '\n') {
        if (byte == '\n' && m_ignore_lf)
            return;

        usb_terminal_write((uint8_t const *)"\r\n", 2);

        m_line[m_line_size] = '\0';
        m_line_handler(m_line);
        m_line_size = 0;
        m_ignore_lf = byte == '\r';
        return;
    }

    m_ignore_lf = false;

    if (m_line_size < USB_TERMINAL_BUFFER_SIZE - 1) {
        m_line[m_line_size++] = (char)byte;
        usb_terminal_write(&byte, 1);
    }
}

static void usb_terminal_receive(uint8_t const * data, size_t size) {
    for (size_t i = 0; i < size; i++)
        usb_terminal_receive_byte(data[i]);
}

void usb_terminal_write(uint8_t const * data, size_t size) {
    usb_port_write(data, size);
}
