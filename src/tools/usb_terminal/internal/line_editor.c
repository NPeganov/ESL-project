#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "line_editor.h"

static char m_line[LINE_EDITOR_BUFFER_SIZE];
static size_t m_line_size;
static size_t m_cursor_position;
static bool m_line_changed;
static line_editor_output_handler_t m_output_handler;

// Internal function declarations.
static void append_cursor_move(
    uint8_t * output,
    size_t * output_size,
    size_t count,
    uint8_t direction);
static void move_cursor(size_t count, uint8_t direction);

// Initializes the editor and registers its terminal output handler.
bool line_editor_init(line_editor_output_handler_t output_handler) {
    if (output_handler == NULL) return false;

    m_output_handler = output_handler;
    line_editor_reset();

    return true;
}

// Returns the current editable line.
char const * line_editor_get_line(void) {
    return m_line;
}

// Replaces the current line and places the cursor at its end.
bool line_editor_set_line(char const * line) {
    if (line == NULL) return false;

    size_t line_size = strlen(line);
    if (line_size >= sizeof(m_line)) return false;

    memcpy(m_line, line, line_size + 1);
    m_line_size = line_size;
    m_cursor_position = line_size;
    m_line_changed = true;
    line_editor_refresh();

    return true;
}

// Clear editor state after a completed input line.
void line_editor_reset(void) {
    m_line[0] = '\0';
    m_line_size = 0;
    m_cursor_position = 0;
    m_line_changed = false;
}

// Insert a character at the cursor, preserving the text to its right.
bool line_editor_insert(uint8_t data) {
    if (m_line_size >= sizeof(m_line) - 1) return false;

    memmove(
        &m_line[m_cursor_position + 1],
        &m_line[m_cursor_position],
        m_line_size - m_cursor_position + 1);

    m_line[m_cursor_position] = (char)data;
    m_line_size++;
    m_cursor_position++;
    m_line_changed = true;

    return true;
}

// Redraw the single-line input and restore the logical cursor position.
void line_editor_refresh(void) {
    if (!m_line_changed || m_output_handler == NULL) return;

    uint8_t output[LINE_EDITOR_BUFFER_SIZE + 16];
    size_t output_size = 0;

    // Return to the line start, redraw its contents, and clear any stale suffix.
    output[output_size++] = '\r';
    memcpy(&output[output_size], m_line, m_line_size);
    output_size += m_line_size;
    output[output_size++] = 0x1B;
    output[output_size++] = '[';
    output[output_size++] = 'K';

    // Restore the cursor from the line end to its logical position.
    append_cursor_move(
        output,
        &output_size,
        m_line_size - m_cursor_position,
        'D');

    m_output_handler(output, output_size);
    m_line_changed = false;
}

// Remove the character before the cursor.
void line_editor_backspace(void) {
    if (m_cursor_position == 0) return;

    memmove(
        &m_line[m_cursor_position - 1],
        &m_line[m_cursor_position],
        m_line_size - m_cursor_position + 1);

    m_line_size--;
    m_cursor_position--;
    m_line_changed = true;
    line_editor_refresh();
}

// Remove the character at the cursor.
void line_editor_delete(void) {
    if (m_cursor_position >= m_line_size) return;

    memmove(
        &m_line[m_cursor_position],
        &m_line[m_cursor_position + 1],
        m_line_size - m_cursor_position);

    m_line_size--;
    m_line_changed = true;
    line_editor_refresh();
}

// Move one character to the left.
void line_editor_move_left(void) {
    if (m_cursor_position == 0) return;

    m_cursor_position--;
    move_cursor(1, 'D');
}

// Move one character to the right.
void line_editor_move_right(void) {
    if (m_cursor_position >= m_line_size) return;

    m_cursor_position++;
    move_cursor(1, 'C');
}

// Move to the beginning of the line.
void line_editor_move_home(void) {
    if (m_cursor_position == 0) return;

    size_t distance = m_cursor_position;
    m_cursor_position = 0;
    move_cursor(distance, 'D');
}

// Move to the end of the line.
void line_editor_move_end(void) {
    if (m_cursor_position == m_line_size) return;

    size_t distance = m_line_size - m_cursor_position;
    m_cursor_position = m_line_size;
    move_cursor(distance, 'C');
}

// Append a relative cursor movement as a compact ANSI CSI sequence.
static void append_cursor_move(
    uint8_t * output,
    size_t * output_size,
    size_t count,
    uint8_t direction) {
    if (count == 0) return;

    uint8_t digits[3];
    size_t digit_count = 0;

    // Convert the movement distance to decimal digits.
    while (count > 0) {
        digits[digit_count++] = (uint8_t)('0' + count % 10);
        count /= 10;
    }

    output[(*output_size)++] = 0x1B;
    output[(*output_size)++] = '[';

    while (digit_count > 0)
        output[(*output_size)++] = digits[--digit_count];

    output[(*output_size)++] = direction;
}

// Send a relative cursor movement as a separate terminal update.
static void move_cursor(size_t count, uint8_t direction) {
    uint8_t output[8];
    size_t output_size = 0;

    append_cursor_move(output, &output_size, count, direction);
    if (output_size > 0) m_output_handler(output, output_size);
}
