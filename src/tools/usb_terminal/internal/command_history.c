#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "command_history.h"
#include "line_editor.h"

#define HISTORY_MAX_COMMANDS 10

static char m_commands[HISTORY_MAX_COMMANDS][USB_TERMINAL_LINE_BUFFER_SIZE];
static size_t m_oldest_command_idx; // Index of the oldest stored command.
static size_t m_command_count; // Number of stored commands.
static size_t m_navigation_position; // Position relative to the newest command; 0 means the saved line.
static char m_saved_line[USB_TERMINAL_LINE_BUFFER_SIZE]; // Line saved when history navigation starts.
static bool m_navigation_active; // Indicates whether history navigation is active.

// Internal function declarations.
static size_t get_command_index(size_t navigation_position);

// Resets the command history and navigation state.
void history_init(void) {
    m_oldest_command_idx = 0;
    m_command_count = 0;
    history_reset_navigation();
}

// Adds a command, discarding the oldest one when the history is full.
void history_add(char const * command) {
    if (command == NULL) return;

    size_t command_size = strlen(command);
    if (command_size == 0 || command_size >= USB_TERMINAL_LINE_BUFFER_SIZE) return;

    // A new command ends any navigation session, even when it is a duplicate.
    history_reset_navigation();

    // Avoid storing the same command twice in succession.
    if (m_command_count > 0) {
        size_t latest_command_idx = get_command_index(1);
        if (strcmp(m_commands[latest_command_idx], command) == 0) return;
    }

    // Append at the next free position or replace the oldest entry.
    size_t command_idx = m_oldest_command_idx + m_command_count;
    if (command_idx >= HISTORY_MAX_COMMANDS)
        command_idx -= HISTORY_MAX_COMMANDS;

    if (m_command_count == HISTORY_MAX_COMMANDS) {
        command_idx = m_oldest_command_idx;
        m_oldest_command_idx++;
        if (m_oldest_command_idx == HISTORY_MAX_COMMANDS)
            m_oldest_command_idx = 0;
    } else m_command_count = m_command_count + 1;

    memcpy(m_commands[command_idx], command, command_size + 1);
}

// Returns an older command, saving the current line when navigation starts.
char const * history_previous(char const * current_line) {
    if (m_command_count == 0 || current_line == NULL) return NULL;

    // Save the current line only when starting a new navigation session.
    if (!m_navigation_active) {
        size_t current_line_size = strlen(current_line);
        if (current_line_size >= USB_TERMINAL_LINE_BUFFER_SIZE) return NULL;

        memcpy(m_saved_line, current_line, current_line_size + 1);
        m_navigation_position = 0;
        m_navigation_active = true;
    }

    // Move toward older commands, stopping at the oldest available entry.
    if (m_navigation_position < m_command_count)
        m_navigation_position++;

    return m_commands[get_command_index(m_navigation_position)];
}

// Returns a newer command or restores the line saved before navigation.
char const * history_next(void) {
    char const * command = NULL;

    if (m_navigation_active) {
        // Move toward newer commands while still inside the stored history.
        if (m_navigation_position > 1) {
            m_navigation_position--;
            command = m_commands[get_command_index(m_navigation_position)];
        } else {
            // Leave history navigation and restore the original unfinished line.
            m_navigation_position = 0;
            m_navigation_active = false;
            command = m_saved_line;
        }
    }

    return command;
}

// Ends history navigation without clearing stored commands.
void history_reset_navigation(void) {
    m_navigation_position = 0;
    m_navigation_active = false;
}

// Returns the array index of a command at the given position, counting backward from the newest command.
static size_t get_command_index(size_t navigation_position) {
    size_t command_idx = m_oldest_command_idx + m_command_count - navigation_position;

    if (command_idx >= HISTORY_MAX_COMMANDS)
        command_idx -= HISTORY_MAX_COMMANDS;

    return command_idx;
}
