#ifndef _COMMAND_HISTORY_H_
#define _COMMAND_HISTORY_H_

// Resets the command history and navigation state.
void history_init(void);

// Adds a command unless it is empty or duplicates the most recent command.
void history_add(char const * command);

// Returns an older command, saving the current line when navigation starts.
char const * history_previous(char const * current_line);

// Returns a newer command or restores the line saved before navigation.
char const * history_next(void);

// Ends history navigation without clearing stored commands.
void history_reset_navigation(void);

#endif
