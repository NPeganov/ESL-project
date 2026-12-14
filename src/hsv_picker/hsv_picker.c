#include <stdbool.h>
#include <stdint.h>

#include "app_error.h"

#include "tools/btn/btn.h"
#include "leds_control/leds_control.h"
#include "tools/common_utils/color.h"
#include "hsv_picker_log.h"
#include "hardware/timer_service/timer_service.h"

#include "hsv_picker.h"
#include "hsv_picker_state.h"

// DOUBLE_PRESS advances the input mode; HOLD adjusts its component until
// RELEASE.
// The yellow LED indicates the current input mode.

// The last two device-ID digits define the initial Hue as a percentage.
#define DEVICE_ID "6609"
#define HSV_MAX_SATURATION 100  // Maximum initial Saturation.
#define HSV_MAX_VALUE 100       // Maximum initial Value.

typedef enum {
    MODE_NO_INPUT,
    MODE_HUE,
    MODE_SATURATION,
    MODE_BRIGHTNESS
} hsv_picker_mode_t;

// Selected input mode and active-change state.
static hsv_picker_mode_t m_input_mode;
static bool m_parameter_change_active;

// Button event handling.
static void button_event_handler(btn_event_t event);
static void button_hold(void);
static void button_release(void);

// Input mode and indication helpers.
static void advance_mode(void);
static void set_yellow_pattern(lc_yellow_pattern_t pattern);
static void log_parameter_change(char const * event);

// Initial device-specific HSV configuration.
static uint16_t get_initial_hue(void);


// Initialize dependencies and restore the saved color or set the
// device-specific default.
// Button processing starts separately, after the initial indication is
// prepared.
bool hsv_picker_init(void) {
    if (!timer_service_init()) return false;
    if (!lc_init()) return false;

    color_hsv_t hsv;
    picker_state_result_t state_result;

    m_input_mode = MODE_NO_INPUT;
    m_parameter_change_active = false;

    // Restore the saved color or queue the device-specific default.
    state_result = picker_state_load(&hsv);
    if (state_result == PICKER_STATE_NOT_FOUND) {
        hsv.hue = get_initial_hue();
        hsv.saturation = HSV_MAX_SATURATION;
        hsv.value = HSV_MAX_VALUE;

        if (!picker_state_schedule_save(&hsv)) return false;
    } else if (state_result != PICKER_STATE_SUCCESS) {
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

// Process queued color saves from the main loop.
void hsv_picker_process(void) {
    if (!picker_state_process())
        APP_ERROR_HANDLER(NRF_ERROR_INTERNAL);
}

// Apply an RGB color and log it only when the LED control layer accepts it.
color_parameter_t hsv_picker_set_rgb(
    uint16_t red, uint16_t green, uint16_t blue) {
    color_parameter_t result = lc_set_rgb(red, green, blue);

    if (result == COLOR_PARAMETERS_OK)
        log_set_rgb(red, green, blue);

    return result;
}

// Apply an HSV color and log it only when the LED control layer accepts it.
color_parameter_t hsv_picker_set_hsv(
    uint16_t hue, uint16_t saturation, uint16_t value) {
    color_parameter_t result = lc_set_hsv(hue, saturation, value);

    if (result == COLOR_PARAMETERS_OK)
        log_set_hsv(hue, saturation, value);

    return result;
}

// Validate the RGB values and queue the corresponding color for storage.
color_parameter_t hsv_picker_save_color_rgb(
    uint16_t red, uint16_t green, uint16_t blue) {
    if (color_validate_rgb(red, green, blue) != COLOR_PARAMETERS_OK)
        return color_validate_rgb(red, green, blue);

    color_rgb_t rgb;
    color_hsv_t hsv;

    rgb.red = (uint8_t)red;
    rgb.green = (uint8_t)green;
    rgb.blue = (uint8_t)blue;
    hsv = color_rgb_to_hsv(rgb);

    if (!picker_state_schedule_save(&hsv))
        APP_ERROR_HANDLER(NRF_ERROR_INTERNAL);

    return COLOR_PARAMETERS_OK;
}

// Validate the HSV values and queue the color for storage.
color_parameter_t hsv_picker_save_color_hsv(
    uint16_t hue, uint16_t saturation, uint16_t value) {
    if (color_validate_hsv(hue, saturation, value) != COLOR_PARAMETERS_OK)
        return color_validate_hsv(hue, saturation, value);

    color_hsv_t hsv;

    hsv.hue = hue;
    hsv.saturation = (uint8_t)saturation;
    hsv.value = (uint8_t)value;

    if (!picker_state_schedule_save(&hsv))
        APP_ERROR_HANDLER(NRF_ERROR_INTERNAL);

    return COLOR_PARAMETERS_OK;
}

// Route button events to the active action; single presses are intentionally
// ignored.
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
    if (m_parameter_change_active || m_input_mode == MODE_NO_INPUT) return;

    // Map the user-facing mode to the corresponding LED-control parameter.
    lc_change_parameter_t parameter = LC_HUE;

    switch (m_input_mode) {
        case MODE_NO_INPUT: return;
        case MODE_HUE: parameter = LC_HUE; break;
        case MODE_SATURATION: parameter = LC_SATURATION; break;
        case MODE_BRIGHTNESS: parameter = LC_VALUE; break;
    }

    lc_start_hsv_change(parameter);

    m_parameter_change_active = true;
    log_parameter_change("started");
}

// Stop the active component change when the button is released.
static void button_release(void) {
    // Nothing to do if no HSV change is active.
    if (!m_parameter_change_active) return;

    lc_stop_hsv_change();
    m_parameter_change_active = false;
    log_parameter_change("finished");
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
            log_mode_changed("HUE");
            break;

        case MODE_HUE:
            m_input_mode = MODE_SATURATION;
            set_yellow_pattern(LC_YELLOW_FAST_BLINK);
            log_mode_changed("SATURATION");
            break;

        case MODE_SATURATION:
            m_input_mode = MODE_BRIGHTNESS;
            set_yellow_pattern(LC_YELLOW_ON);
            log_mode_changed("BRIGHTNESS");
            break;

        case MODE_BRIGHTNESS:
        default:
            m_input_mode = MODE_NO_INPUT;
            set_yellow_pattern(LC_YELLOW_OFF);
            {
                uint16_t hue;
                uint8_t saturation;
                uint8_t value;

                // Save the final color when leaving the last adjustment mode.
                lc_get_hsv(&hue, &saturation, &value);
                hsv_picker_save_color_hsv(hue, saturation, value);
            }
            log_mode_changed("NO_INPUT");
            break;
    }
}

// Log the selected component's value when adjustment starts or finishes.
// BRIGHTNESS is the user-facing name for HSV Value.
static void log_parameter_change(char const * event) {
    uint16_t hue;
    uint8_t saturation;
    uint8_t value;

    lc_get_hsv(&hue, &saturation, &value);

    switch (m_input_mode) {
        case MODE_HUE:
            log_hue_change(event, hue);
            break;

        case MODE_SATURATION:
            log_saturation_change(event, saturation);
            break;

        case MODE_BRIGHTNESS:
            log_brightness_change(event, value);
            break;
        default: break;
    }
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
