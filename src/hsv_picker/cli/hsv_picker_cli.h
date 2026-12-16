#ifndef _HSV_PICKER_CLI_H_
#define _HSV_PICKER_CLI_H_

#include <stdbool.h>

// Initialize the HSV Picker CLI and its USB terminal.
bool hsv_picker_cli_init(void);

// Process USB terminal events and pending input.
void hsv_picker_cli_process(void);

#endif
