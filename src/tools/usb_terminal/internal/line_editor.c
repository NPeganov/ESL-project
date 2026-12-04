#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "line_editor.h"
#include "terminal_escape.h"

static char m_line[USB_TERMINAL_LINE_BUFFER_SIZE];
static size_t m_line_size;
static size_t m_cursor_position;
static bool m_line_refresh_pending;
static line_editor_output_handler_t m_output_handler;

#define CHAR_DIRECTION_LEFT  (-1)
#define CHAR_DIRECTION_RIGHT (1)

// Internal function declarations.
static uint8_t get_neighbour_char_size(char const * buffer, size_t cursor, int8_t direction);
static size_t count_characters(size_t start, size_t end);
static size_t create_cursor_move_sequence(uint8_t * output, size_t count, uint8_t direction);
static void send_cursor_move(size_t count, uint8_t direction);

// Return the byte length of the UTF-8 character next to the cursor.
static uint8_t get_neighbour_char_size(char const * buffer, size_t cursor, int8_t direction) {
    size_t position = cursor;

    if (direction == CHAR_DIRECTION_LEFT) position--;

    // A UTF-8 character has at most three continuation bytes.
    for (uint8_t i = 0; i < 3; i++) {
        if (((uint8_t)buffer[position] & 0xC0) != 0x80) break;

        if (direction == CHAR_DIRECTION_LEFT) position--;
        else position++;
    }

    uint8_t first_byte = (uint8_t)buffer[position];

    if ((first_byte & 0x80) == 0) return 1;
    if ((first_byte & 0xE0) == 0xC0) return 2;
    if ((first_byte & 0xF0) == 0xE0) return 3;
    return 4;
}

// Count UTF-8 characters in a byte range for terminal cursor movement.
static size_t count_characters(size_t start, size_t end) {
    size_t count = 0;

    while (start < end) {
        start += get_neighbour_char_size(m_line, start, CHAR_DIRECTION_RIGHT);
        count++;
    }

    return count;
}

// Initializes the editor and registers its terminal output handler.
bool editor_init(line_editor_output_handler_t output_handler) {
    if (output_handler == NULL) return false;

    m_output_handler = output_handler;
    editor_reset();

    return true;
}

// Clear editor state after a completed input line.
void editor_reset(void) {
    m_line[0] = '\0';
    m_line_size = 0;
    m_cursor_position = 0;
    m_line_refresh_pending = false;
}

// Returns the current editable line.
char const * editor_get_line(void) {
    return m_line;
}

// Replaces the current line and places the cursor at its end.
bool editor_set_line(char const * line) {
    if (line == NULL) return false;

    size_t line_size = strlen(line);
    if (line_size >= sizeof(m_line)) return false;

    memcpy(m_line, line, line_size + 1);
    m_line_size = line_size;
    m_cursor_position = line_size;
    m_line_refresh_pending = true;

    return true;
}

// Insert one byte at the cursor, preserving the text to its right.
bool editor_insert_byte(uint8_t byte) {
    if (m_line_size >= sizeof(m_line) - 1) return false;

    memmove(&m_line[m_cursor_position + 1],
        &m_line[m_cursor_position],
        m_line_size - m_cursor_position + 1);

    m_line[m_cursor_position] = (char)byte;
    m_line_size++;
    m_cursor_position++;
    m_line_refresh_pending = true;

    return true;
}

// Remove the character before the cursor.
void editor_handle_backspace(void) {
    if (m_cursor_position == 0) return;

    size_t char_size = get_neighbour_char_size(m_line, m_cursor_position, CHAR_DIRECTION_LEFT);

    memmove(&m_line[m_cursor_position - char_size],
        &m_line[m_cursor_position],
        m_line_size - m_cursor_position + 1);

    m_line_size -= char_size;
    m_cursor_position -= char_size;
    m_line_refresh_pending = true;
}

// Remove the character at the cursor.
void editor_handle_delete(void) {
    if (m_cursor_position >= m_line_size) return;

    size_t char_size = get_neighbour_char_size(m_line, m_cursor_position, CHAR_DIRECTION_RIGHT);

    memmove(&m_line[m_cursor_position],
        &m_line[m_cursor_position + char_size],
        m_line_size - m_cursor_position - char_size + 1);

    m_line_size -= char_size;
    m_line_refresh_pending = true;
}

// Move one character to the left.
void editor_move_left(void) {
    if (m_cursor_position == 0) return;

    m_cursor_position -= get_neighbour_char_size(m_line, m_cursor_position, CHAR_DIRECTION_LEFT);
    send_cursor_move(1, TERMINAL_CSI_CURSOR_BACKWARD);
}

// Move one character to the right.
void editor_move_right(void) {
    if (m_cursor_position >= m_line_size) return;

    m_cursor_position += get_neighbour_char_size(m_line, m_cursor_position, CHAR_DIRECTION_RIGHT);
    send_cursor_move(1, TERMINAL_CSI_CURSOR_FORWARD);
}

// Move to the beginning of the line.
void editor_move_home(void) {
    if (m_cursor_position == 0) return;

    size_t distance = count_characters(0, m_cursor_position);
    m_cursor_position = 0;
    send_cursor_move(distance, TERMINAL_CSI_CURSOR_BACKWARD);
}

// Move to the end of the line.
void editor_move_end(void) {
    if (m_cursor_position == m_line_size) return;

    size_t distance = count_characters(m_cursor_position, m_line_size);
    m_cursor_position = m_line_size;
    send_cursor_move(distance, TERMINAL_CSI_CURSOR_FORWARD);
}

// Redraw the line and restore the cursor, retaining failed updates for retry.
void editor_refresh_line(void) {
    if (!m_line_refresh_pending || m_output_handler == NULL) return;

    uint8_t output[USB_TERMINAL_LINE_BUFFER_SIZE + 16];
    size_t output_size = 0;

    // Return to the line start, redraw its contents, and clear any stale suffix.
    output[output_size++] = '\r';
    memcpy(&output[output_size], m_line, m_line_size);
    output_size += m_line_size;
    output[output_size++] = TERMINAL_ESCAPE_CHARACTER;
    output[output_size++] = TERMINAL_CSI_SEQUENCE_START;
    output[output_size++] = TERMINAL_CSI_ERASE_LINE;

    // Restore the cursor from the line end to its logical position.
    uint8_t cursor_move_sequence[8];
    size_t cursor_move_sequence_size = create_cursor_move_sequence(
        cursor_move_sequence,
        count_characters(m_cursor_position, m_line_size),
        TERMINAL_CSI_CURSOR_BACKWARD);
    memcpy(&output[output_size], cursor_move_sequence, cursor_move_sequence_size);
    output_size += cursor_move_sequence_size;

    m_line_refresh_pending = !m_output_handler(output, output_size);
}

// Return the byte length of the UTF-8 character next to the cursor.
static uint8_t get_neighbour_char_size(char const * buffer, size_t cursor, int8_t direction) {
    size_t position = cursor;

    if (direction == CHAR_DIRECTION_LEFT) position--;

    // A UTF-8 character has at most three continuation bytes.
    for (uint8_t i = 0; i < 3; i++) {
        if (((uint8_t)buffer[position] & 0xC0) != 0x80) break;

        if (direction == CHAR_DIRECTION_LEFT) position--;
        else position++;
    }

    uint8_t first_byte = (uint8_t)buffer[position];

    if ((first_byte & 0x80) == 0) return 1;
    if ((first_byte & 0xE0) == 0xC0) return 2;
    if ((first_byte & 0xF0) == 0xE0) return 3;
    return 4;
}

// Count UTF-8 characters in a byte range for terminal cursor movement.
static size_t count_characters(size_t start, size_t end) {
    size_t count = 0;

    while (start < end) {
        start += get_neighbour_char_size(m_line, start, CHAR_DIRECTION_RIGHT);
        count++;
    }

    return count;
}

// Create an ANSI CSI sequence for relative cursor movement.
static size_t create_cursor_move_sequence(uint8_t * output, size_t count, uint8_t direction) {
    if (count == 0) return 0;

    size_t output_size = 0;

    output[output_size++] = TERMINAL_ESCAPE_CHARACTER;
    output[output_size++] = TERMINAL_CSI_SEQUENCE_START;

    if (count >= 100)
        output[output_size++] = (uint8_t)('0' + count / 100);

    if (count >= 10)
        output[output_size++] = (uint8_t)('0' + count / 10 % 10);

    output[output_size++] = (uint8_t)('0' + count % 10);
    output[output_size++] = direction;

    return output_size;
}

// Send a relative cursor movement unless a full redraw is still pending.
static void send_cursor_move(size_t count, uint8_t direction) {
    if (m_line_refresh_pending) return;

    uint8_t cursor_move_sequence[8];
    size_t cursor_move_sequence_size = create_cursor_move_sequence(
        cursor_move_sequence,
        count,
        direction);

    if (cursor_move_sequence_size > 0 &&
        !m_output_handler(cursor_move_sequence, cursor_move_sequence_size))
        m_line_refresh_pending = true;
}
