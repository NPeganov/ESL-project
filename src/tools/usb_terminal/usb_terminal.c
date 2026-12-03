#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "hardware/usb_port/usb_port.h"
#include "tools/usb_logger/usb_logger.h"

#include "internal/command_history.h"
#include "internal/eol_detector.h"
#include "internal/control_decoder.h"
#include "internal/line_editor.h"

#include "usb_terminal.h"

static usb_terminal_line_result_t m_line_error;
static usb_terminal_line_handler_t m_line_handler;
static eol_detector_t m_eol_detector;
static control_decoder_t m_control_decoder;

// Internal function declarations.
static void receive(uint8_t const * data, size_t size);
static void process_input_event(control_decoder_event_t event, uint8_t data);
static void process_detected_data(eol_detector_result_t result, uint8_t const * data, size_t size);
static void complete_line(void);

// Initialize control decoding, line editing, history, and the USB port.
bool usb_terminal_init(usb_terminal_line_handler_t line_handler, char const * line_ending) {
    if (line_handler == NULL || line_ending == NULL) return false;
    if (!eol_detector_init(&m_eol_detector, line_ending, process_detected_data)) return false;
    if (!control_decoder_init(&m_control_decoder, process_input_event)) return false;
    if (!line_editor_init(usb_terminal_write)) return false;

    command_history_init();
    m_line_handler = line_handler;
    m_line_error = USB_TERMINAL_LINE_OK;

    return usb_port_init(receive);
}

// Process USB events and retry any line display update that could not be queued.
void usb_terminal_process(void) {
    usb_port_process();
    line_editor_process();
}

// Parse incoming bytes before passing ordinary data to the EOL detector.
static void receive(uint8_t const * data, size_t size) {
    for (size_t i = 0; i < size; i++)
        LOG_INFO("USB RX: 0x%02X", (unsigned int)data[i]);

    control_decoder_parse(&m_control_decoder, data, size);
    line_editor_process();
}

// Flush pending text before applying a non-character key event.
static void process_input_event(control_decoder_event_t event, uint8_t data) {
    LOG_INFO("USB EVENT: %u data=0x%02X", (unsigned int)event, (unsigned int)data);

    if (event != CONTROL_DECODER_DATA) line_editor_process();

    switch (event) {
        case CONTROL_DECODER_DATA:
            eol_detector_process(&m_eol_detector, &data, 1);
            break;

        case CONTROL_DECODER_BACKSPACE:
            command_history_reset_navigation();
            line_editor_backspace();
            break;

        case CONTROL_DECODER_DELETE:
            command_history_reset_navigation();
            line_editor_delete();
            break;

        case CONTROL_DECODER_LEFT:
            command_history_reset_navigation();
            line_editor_move_left();
            break;

        case CONTROL_DECODER_RIGHT:
            command_history_reset_navigation();
            line_editor_move_right();
            break;

        case CONTROL_DECODER_HOME:
            command_history_reset_navigation();
            line_editor_move_home();
            break;

        case CONTROL_DECODER_END:
            command_history_reset_navigation();
            line_editor_move_end();
            break;

        case CONTROL_DECODER_UP: {
            char const * previous_command =
                command_history_previous(line_editor_get_line());

            if (previous_command != NULL)
                line_editor_set_line(previous_command);
            break;
        }

        case CONTROL_DECODER_DOWN: {
            char const * next_command = command_history_next();

            if (next_command != NULL)
                line_editor_set_line(next_command);
            break;
        }
    }
}

// Process ordinary bytes and completed line endings reported by the EOL detector.
static void process_detected_data(
    eol_detector_result_t result,
    uint8_t const * data,
    size_t size) {
    LOG_INFO("USB DATA: result=%u size=%u", (unsigned int)result, (unsigned int)size);

    if (result == EOL_DETECTOR_EOL) {
        line_editor_process();
        usb_terminal_write(
            (uint8_t const *)USB_TERMINAL_EOL_CRLF,
            sizeof(USB_TERMINAL_EOL_CRLF) - 1);
        complete_line();
        return;
    }

    // Editing a line after history navigation starts a new navigation session.
    command_history_reset_navigation();

    // Insert valid characters; continue echoing bytes after the line becomes invalid.
    for (size_t i = 0; i < size; i++) {
        if (m_line_error == USB_TERMINAL_LINE_OK && data[i] != '\0') {
            if (!line_editor_insert(data[i])) {
                m_line_error = USB_TERMINAL_LINE_TOO_LONG;
                line_editor_process();
                usb_terminal_write(&data[i], 1);
            }
        } else {
            if (m_line_error == USB_TERMINAL_LINE_OK)
                m_line_error = USB_TERMINAL_LINE_INVALID;

            line_editor_process();
            usb_terminal_write(&data[i], 1);
        }
    }
}

// Report the completed line and retain its contents for the duration of the callback.
static void complete_line(void) {
    usb_terminal_line_result_t result = m_line_error;
    char const * line = NULL;

    if (result == USB_TERMINAL_LINE_OK) {
        line = line_editor_get_line();
        if (line[0] != '\0') command_history_add(line);
    }

    m_line_error = USB_TERMINAL_LINE_OK;
    command_history_reset_navigation();
    m_line_handler(result, line);
    line_editor_reset();
}

bool usb_terminal_write(uint8_t const * data, size_t size) {
    return usb_port_write(data, size);
}
