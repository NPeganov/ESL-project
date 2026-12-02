#ifndef _COMMAND_HISTORY_H_
#define _COMMAND_HISTORY_H_

#define COMMAND_HISTORY_MAX_COMMANDS 10
#define COMMAND_HISTORY_LINE_SIZE 512

// Initializes the command history and clears all stored commands.
void command_history_init(void);

// Adds a non-empty command unless it duplicates the most recent command.
void command_history_add(char const * command);

// Returns the previous command, saving the current line when navigation begins.
char const * command_history_previous(char const * current_line);

// Returns the next command or the saved current line when leaving the history.
char const * command_history_next(void);

// Ends history navigation without clearing the stored commands.
void command_history_reset_navigation(void);

#endif
