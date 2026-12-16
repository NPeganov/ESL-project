#include <stdbool.h>

#include "app_error.h"

#include "tools/usb_logger/usb_logger.h"
#include "hsv_picker/hsv_picker.h"
#include "tools/flash_storage/flash_storage.h"
#if ESTC_USB_CLI_ENABLED
#include "hsv_picker/colors_collection/colors_collection.h"
#include "hsv_picker/cli/hsv_picker_cli.h"
#endif

int main(void) {
    usb_logger_init();

    // Initialize shared flash storage before its application-specific users.
    if (flash_storage_init() != FLASH_STORAGE_SUCCESS)
        APP_ERROR_HANDLER(NRF_ERROR_INTERNAL);

#if ESTC_USB_CLI_ENABLED
    if (cc_init() != CC_SUCCESS)
        APP_ERROR_HANDLER(NRF_ERROR_INTERNAL);
#endif

    // Initialize the HSV Picker and prepare its initial indication.
    if (!hsv_picker_init())
        APP_ERROR_HANDLER(NRF_ERROR_INTERNAL);

    // Enable button interaction.
    hsv_picker_start();

#if ESTC_USB_CLI_ENABLED
    // Initialize the CLI only after the HSV Picker is ready to accept commands.
    if (!hsv_picker_cli_init())
        APP_ERROR_HANDLER(NRF_ERROR_INTERNAL);
#endif

    // Process CLI input, deferred flash writes, and logging before sleeping.
    while (true) {
#if ESTC_USB_CLI_ENABLED
        hsv_picker_cli_process();
#endif
        hsv_picker_process();
        usb_logger_process();
        __WFE();
    }
}
