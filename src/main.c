#include <stdbool.h>

#include "app_error.h"
#include "nrf_delay.h"

#include "tools/usb_logger/usb_logger.h"

#if ESTC_FLASH_STORAGE_POC_ENABLED
#include "tools/flash_storage_test/flash_storage_test.h"
#elif ESTC_COLORS_COLLECTION_TEST_ENABLED
#include "tools/colors_collection_test/colors_collection_test.h"
#else
#include "hsv_picker/hsv_picker.h"
#include "hsv_picker/colors_collection/colors_collection.h"
#include "tools/flash_storage/flash_storage.h"
#if ESTC_USB_CLI_ENABLED
#include "hsv_picker_cli/hsv_picker_cli.h"
#endif
#endif

int main(void) {
    usb_logger_init();

#if ESTC_FLASH_STORAGE_POC_ENABLED || ESTC_COLORS_COLLECTION_TEST_ENABLED
    // Allow time to connect to the USB logger before running the test.
    for (int i = 0; i < 1500; i++) {
        usb_logger_process();
        nrf_delay_ms(10);
    }

#if ESTC_FLASH_STORAGE_POC_ENABLED
    flash_storage_test_run();
#else
    colors_collection_test_run();
#endif

    while (true) {
        usb_logger_process();
        __WFE();
    }
#else
    // Initialize shared storage before its application-specific users.
    if (flash_storage_init() != FLASH_STORAGE_SUCCESS)
        APP_ERROR_HANDLER(NRF_ERROR_INTERNAL);

    if (cc_init() != CC_SUCCESS)
        APP_ERROR_HANDLER(NRF_ERROR_INTERNAL);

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
#endif
}
