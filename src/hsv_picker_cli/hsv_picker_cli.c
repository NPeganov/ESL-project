#include <stdbool.h>

#include "tools/usb_terminal/usb_terminal.h"

#include "hsv_picker_cli.h"

static void cli_receive(char const * line) {
    (void)line;
}

bool hsv_picker_cli_init(void) {
    return usb_terminal_init(cli_receive);
}
