#ifndef _HSV_PICKER_CLI_H_
#define _HSV_PICKER_CLI_H_

#include <stdbool.h>

// Initialize and register the HSV Picker CLI transport.
bool hsv_picker_cli_init(void);

// Start the CLI after the USB stack has been enabled.
bool hsv_picker_cli_start(void);

// Process pending CLI input and output.
void hsv_picker_cli_process(void);

#endif
