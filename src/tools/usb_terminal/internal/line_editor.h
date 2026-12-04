#ifndef _LINE_EDITOR_H_
#define _LINE_EDITOR_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Buffer size includes the terminating '\0'.
#define USB_TERMINAL_LINE_BUFFER_SIZE 512

// Returns true when the data has been accepted for output.
typedef bool (*line_editor_output_handler_t)(
    uint8_t const * data,
    size_t size);

// Initialization and state.

// Registers the output handler. Returns false if the handler is NULL.
bool editor_init(line_editor_output_handler_t output_handler);

// Clears the line and resets the cursor and display state.
void editor_reset(void);

// Line access.

// Returns a pointer to the editor's internal line buffer.
char const * editor_get_line(void);

// Copies a line into the editor and places the cursor at its end.
// Returns false if line is NULL or does not fit in the buffer.
bool editor_set_line(char const * line);

// Line editing.

// Inserts one byte at the cursor. Returns false if the buffer is full.
// A UTF-8 character may require multiple calls.
bool editor_insert_byte(uint8_t byte);

// Removes the UTF-8 character before the cursor.
void editor_handle_backspace(void);

// Removes the UTF-8 character at the cursor.
void editor_handle_delete(void);

// Cursor movement.

// Moves the cursor one UTF-8 character to the left.
void editor_move_left(void);

// Moves the cursor one UTF-8 character to the right.
void editor_move_right(void);

// Moves the cursor to the beginning of the line.
void editor_move_home(void);

// Moves the cursor to the end of the line.
void editor_move_end(void);

// Display.

// Redraws the line when needed. Failed output is retained for retry.
void editor_refresh_line(void);

#endif
