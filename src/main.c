#include <stdbool.h>
#include <stdint.h>

#include "app_error.h"
#include "app_usbd.h"
#include "app_usbd_serial_num.h"
#include "nrf_drv_usbd.h"

#include "hardware/clock_service/clock_service.h"
#include "hsv_picker/hsv_picker.h"
#include "hsv_picker_cli/hsv_picker_cli.h"
#include "tools/usb_logger/usb_logger.h"

// Handle USB power events for the shared USB stack.
static void usb_state_handler(app_usbd_event_type_t event) {
    switch (event) {
        case APP_USBD_EVT_STOPPED:
            app_usbd_disable();
            break;

        case APP_USBD_EVT_POWER_DETECTED:
            if (!nrf_drv_usbd_is_enabled())
                app_usbd_enable();
            break;

        case APP_USBD_EVT_POWER_REMOVED:
            app_usbd_stop();
            break;

        case APP_USBD_EVT_POWER_READY:
            if (!nrf_drv_usbd_is_started())
                app_usbd_start();
            break;

        default:
            break;
    }
}

// Initialize the USB stack before registering either CDC ACM class.
static bool usb_stack_init(void) {
    if (!clock_service_init()) return false;

    app_usbd_serial_num_generate();

    static const app_usbd_config_t usbd_config = {
        .ev_handler = app_usbd_event_execute,
        .ev_state_proc = usb_state_handler
    };

    return app_usbd_init(&usbd_config) == NRF_SUCCESS;
}

int main(void) {
    if (!usb_stack_init())
        APP_ERROR_HANDLER(NRF_ERROR_INTERNAL);

    // Register the logger's CDC ACM class on the shared USB stack.
    usb_logger_init();

    // Register the CLI's CDC ACM class after the logger.
    if (!hsv_picker_cli_init())
        APP_ERROR_HANDLER(NRF_ERROR_INTERNAL);

    // Enable USB power detection only after both CDC ACM classes are registered.
    APP_ERROR_CHECK(app_usbd_power_events_enable());

    if (!hsv_picker_cli_start())
        APP_ERROR_HANDLER(NRF_ERROR_INTERNAL);

    // Initialize the HSV Picker and prepare its initial indication.
    if (!hsv_picker_init())
        APP_ERROR_HANDLER(NRF_ERROR_INTERNAL);

    // Enable user interaction.
    hsv_picker_start();

    // Process USB events, CLI input, deferred flash writes, and logging.
    while (true) {
        while (app_usbd_event_queue_process()) {
        }

        hsv_picker_process();
        hsv_picker_cli_process();
        usb_logger_process();

        __WFE();
    }
}
