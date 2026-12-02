#include <stdbool.h>
#include <stdint.h>

#include "app_error.h"

#include "hsv_picker/hsv_picker.h"
#include "hsv_picker_cli/hsv_picker_cli.h"
#include "tools/usb_logger/usb_logger.h"
#include "tools/usb_terminal/usb_terminal.h"

int main(void) {
#ifdef ESTC_USB_LOGGER_ENABLED
    usb_logger_init();
#endif

    // Initialize the HSV Picker command-line interface.
    if (!hsv_picker_cli_init())
        APP_ERROR_HANDLER(NRF_ERROR_INTERNAL);

    // Initialize the HSV Picker and prepare its initial indication.
    if (!hsv_picker_init())
        APP_ERROR_HANDLER(NRF_ERROR_INTERNAL);

    // Enable user interaction.
    hsv_picker_start();

    // Process deferred flash writes, terminal input, and logging, then sleep until an event.
    while (true) {
        hsv_picker_process();
        usb_terminal_process();
#ifdef ESTC_USB_LOGGER_ENABLED
        usb_logger_process();
#endif
        __WFE();
    }
}
