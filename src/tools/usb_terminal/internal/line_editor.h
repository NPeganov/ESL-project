#ifndef _LINE_EDITOR_H_
#define _LINE_EDITOR_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define LINE_EDITOR_BUFFER_SIZE 512

// Sends a complete display update to the terminal.
typedef bool (*line_editor_output_handler_t)(
    uint8_t const * data,
    size_t size);

// Initializes the editor and registers its terminal output handler.
bool line_editor_init(line_editor_output_handler_t output_handler);

// Returns the current editable line.
char const * line_editor_get_line(void);

// Replaces the current line and places the cursor at its end.
bool line_editor_set_line(char const * line);

// Clears the current line without changing the terminal display.
void line_editor_reset(void);

// Inserts a character at the cursor, returning false when the buffer is full.
bool line_editor_insert(uint8_t data);

// Flushes pending line changes to the terminal.
void line_editor_refresh(void);

// Removes the character before the cursor.
void line_editor_backspace(void);

// Removes the character at the cursor.
void line_editor_delete(void);

// Moves the cursor without changing the current line.
void line_editor_move_left(void);
void line_editor_move_right(void);
void line_editor_move_home(void);
void line_editor_move_end(void);

#endif
