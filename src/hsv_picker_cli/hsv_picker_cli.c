#include <stdbool.h>

#include "tools/usb_terminal/usb_terminal.h"

#include "hsv_picker_cli.h"

static void cli_receive(usb_terminal_line_result_t result, char const * line) {
    (void)result;
    (void)line;
}

bool hsv_picker_cli_init(void) {
    return usb_terminal_init(cli_receive, USB_TERMINAL_LINE_ENDING_CRLF);
}
