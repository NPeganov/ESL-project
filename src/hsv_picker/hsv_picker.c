#include <stdbool.h>
#include <stdint.h>

#include "app_error.h"

#include "tools/btn/btn.h"
#include "leds_control/leds_control.h"
#include "tools/common_utils/color.h"
#include "hardware/timer_service/timer_service.h"
#include "tools/usb_logger/usb_logger.h"

#include "hsv_picker.h"
#include "hsv_picker_state.h"

// DOUBLE_PRESS advances the input mode; HOLD adjusts it until RELEASE.
// The yellow LED indicates the selected input mode.

// The last two device-ID digits define the initial Hue as a percentage.
#define DEVICE_ID "6609"
#define INITIAL_SATURATION 100  // Maximum initial Saturation.
#define INITIAL_VALUE 100       // Maximum initial Value.

typedef enum {
    MODE_NO_INPUT,
    MODE_HUE,
    MODE_SATURATION,
    MODE_BRIGHTNESS
} hsv_picker_mode_t;

// Selected input mode and active-change state.
static hsv_picker_mode_t m_input_mode;
static bool m_change_active;

// Button event handling.
static void button_event_handler(btn_event_t event);
static void button_hold(void);
static void button_release(void);

// Input mode and indication helpers.
static void advance_mode(void);
static void log_parameter_change(char const * event);
static void set_yellow_pattern(lc_yellow_pattern_t pattern);
static void schedule_current_color_save(void);

// Initial HSV configuration; Hue is derived from the device ID.
static uint16_t get_initial_hue(void);


// Initialize timer and LED control, then restore or initialize the color.
// Flash storage must be initialized by the application before this call.
bool hsv_picker_init(void) {
    color_hsv_t hsv;
    picker_state_result_t picker_state_result;

    if (!timer_service_init()) return false;
    if (!lc_init()) return false;

    m_input_mode = MODE_NO_INPUT;
    m_change_active = false;

    picker_state_result = picker_state_load(&hsv);
    if (picker_state_result == PICKER_STATE_NOT_FOUND) {
        hsv.hue = get_initial_hue();
        hsv.saturation = INITIAL_SATURATION;
        hsv.value = INITIAL_VALUE;

        if (!picker_state_schedule_save(&hsv)) return false;
    } else if (picker_state_result != PICKER_STATE_SUCCESS) {
        return false;
    }

    return lc_set_hsv(hsv.hue, hsv.saturation, hsv.value) ==
           COLOR_PARAMETERS_OK;
}

// Turn off the mode indicator and enable button event processing.
void hsv_picker_start(void) {
    set_yellow_pattern(LC_YELLOW_OFF);

    // Start the button only after the picker state and indication are ready.
    btn_init(button_event_handler);
}

// Process pending color saves from the main loop.
void hsv_picker_process(void) {
    if (!picker_state_process())
        APP_ERROR_HANDLER(NRF_ERROR_INTERNAL);
}

// Apply an RGB color and queue its HSV representation for persistence.
color_parameter_t hsv_picker_set_rgb(
    uint16_t red, uint16_t green, uint16_t blue) {
    color_parameter_t result = lc_set_rgb(red, green, blue);

    if (result == COLOR_PARAMETERS_OK)
        schedule_current_color_save();

    return result;
}

// Apply an HSV color and queue it for persistence.
color_parameter_t hsv_picker_set_hsv(
    uint16_t hue, uint16_t saturation, uint16_t value) {
    color_parameter_t result = lc_set_hsv(hue, saturation, value);

    if (result == COLOR_PARAMETERS_OK)
        schedule_current_color_save();

    return result;
}

// Read the current HSV color.
bool hsv_picker_get_hsv(color_hsv_t *hsv) {
    if (hsv == NULL) return false;

    lc_get_hsv(&hsv->hue, &hsv->saturation, &hsv->value);
    return true;
}

// Route button events to the active action; single presses are ignored.
static void button_event_handler(btn_event_t event) {
    switch (event) {
        case BTN_EVENT_HOLD: button_hold(); break;
        case BTN_EVENT_RELEASE: button_release(); break;
        case BTN_EVENT_DOUBLE_PRESS: advance_mode(); break;
        case BTN_EVENT_PRESS:
        case BTN_EVENT_SINGLE_PRESS:
        default: break;
    }
}

// Start changing the component selected by the current input mode.
static void button_hold(void) {
    // Ignore repeated holds and holds in NO_INPUT mode.
    if (m_change_active || m_input_mode == MODE_NO_INPUT) return;

    // Map the user-facing mode to the corresponding LED-control parameter.
    lc_change_parameter_t parameter = LC_HUE;

    switch (m_input_mode) {
        case MODE_NO_INPUT: return;
        case MODE_HUE: parameter = LC_HUE; break;
        case MODE_SATURATION: parameter = LC_SATURATION; break;
        case MODE_BRIGHTNESS: parameter = LC_VALUE; break;
    }

    lc_start_hsv_change(parameter);
    m_change_active = true;
    log_parameter_change("started");
}

// Stop the active component change and queue the final color for persistence.
static void button_release(void) {
    if (!m_change_active) return;

    lc_stop_hsv_change();
    m_change_active = false;
    log_parameter_change("finished");
    schedule_current_color_save();
}

// Treat an invalid indication pattern as an internal LED-control error.
static void set_yellow_pattern(lc_yellow_pattern_t pattern) {
    if (!lc_set_yellow_pattern(pattern))
        APP_ERROR_HANDLER(NRF_ERROR_INTERNAL);
}

// Cycle HUE -> SATURATION -> BRIGHTNESS -> NO_INPUT and update the yellow LED.
static void advance_mode(void) {
    switch (m_input_mode) {
        case MODE_NO_INPUT:
            m_input_mode = MODE_HUE;
            set_yellow_pattern(LC_YELLOW_SLOW_BLINK);
            break;

        case MODE_HUE:
            m_input_mode = MODE_SATURATION;
            set_yellow_pattern(LC_YELLOW_FAST_BLINK);
            break;

        case MODE_SATURATION:
            m_input_mode = MODE_BRIGHTNESS;
            set_yellow_pattern(LC_YELLOW_ON);
            break;

        case MODE_BRIGHTNESS:
        default:
            m_input_mode = MODE_NO_INPUT;
            set_yellow_pattern(LC_YELLOW_OFF);
            break;
    }

    switch (m_input_mode) {
        case MODE_HUE: log_info("HSV-picker mode changed to HUE"); break;
        case MODE_SATURATION:
            log_info("HSV-picker mode changed to SATURATION");
            break;
        case MODE_BRIGHTNESS:
            log_info("HSV-picker mode changed to BRIGHTNESS");
            break;
        case MODE_NO_INPUT:
            log_info("HSV-picker mode changed to NO_INPUT");
            break;
    }
}

// Log the selected component's value when adjustment starts or finishes.
static void log_parameter_change(char const * event) {
    uint16_t hue;
    uint8_t saturation;
    uint8_t value;

    lc_get_hsv(&hue, &saturation, &value);

    switch (m_input_mode) {
        case MODE_HUE:
            log_info("HUE change %s at %u degrees",
                         event, (unsigned int)hue);
            break;

        case MODE_SATURATION:
            log_info("SATURATION change %s at %u%%",
                         event, (unsigned int)saturation);
            break;

        case MODE_BRIGHTNESS:
            log_info("BRIGHTNESS change %s at %u%%",
                         event, (unsigned int)value);
            break;

        default:
            break;
    }
}

// Queue the current HSV color; flash programming is deferred to the main loop.
static void schedule_current_color_save(void) {
    color_hsv_t hsv;

    if (!hsv_picker_get_hsv(&hsv) || !picker_state_schedule_save(&hsv))
        APP_ERROR_HANDLER(NRF_ERROR_INTERNAL);
}

// Convert the device-ID percentage to Hue degrees; integer division truncates.
// DEVICE_ID "6609" therefore produces an initial Hue of 32 degrees.
static uint16_t get_initial_hue(void) {
    uint8_t length = sizeof(DEVICE_ID) - 1;
    uint8_t percent =
        (DEVICE_ID[length - 2] - '0') * 10 +
        (DEVICE_ID[length - 1] - '0');

    return (uint16_t)(percent * 360 / 100);
}
