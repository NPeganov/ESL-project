#ifndef _LINE_EDITOR_H_
#define _LINE_EDITOR_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define USB_TERMINAL_LINE_BUFFER_SIZE 512

// Writes data to the terminal.
typedef bool (*line_editor_output_handler_t)(
    uint8_t const * data,
    size_t size);

// Initialization.
bool line_editor_init(line_editor_output_handler_t output_handler);

// Line access.
char const * line_editor_get_line(void);
bool line_editor_set_line(char const * line);
void line_editor_reset(void);

// Character editing.
bool line_editor_insert(uint8_t data);
void line_editor_backspace(void);
void line_editor_delete(void);

// Cursor movement.
void line_editor_move_left(void);
void line_editor_move_right(void);
void line_editor_move_home(void);
void line_editor_move_end(void);

// Processes pending display updates.
void line_editor_process(void);

#endif
