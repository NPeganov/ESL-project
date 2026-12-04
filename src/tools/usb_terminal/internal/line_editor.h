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
bool editor_init(line_editor_output_handler_t output_handler);
void editor_reset(void);

// Line access.
char const * editor_get_line(void);
bool editor_set_line(char const * line);

// Line editing.
bool editor_insert_byte(uint8_t byte);
void editor_handle_backspace(void);
void editor_handle_delete(void);

// Cursor movement.
void editor_move_left(void);
void editor_move_right(void);
void editor_move_home(void);
void editor_move_end(void);

// Display.
void editor_refresh_line(void);

#endif
