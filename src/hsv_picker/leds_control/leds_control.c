#include <stdbool.h>
#include <stdint.h>

#include "app_timer.h"
#include "nrf_error.h"

#include "leds_control.h"
#include "tools/leds/leds_pwm.h"
#include "leds_control_hsv.h"
#include "leds_control_yellow.h"

// Both control modules are updated by this shared periodic timer.
#define CONTROL_TIMER_INTERVAL_MS 10

APP_TIMER_DEF(control_timer);

static bool initialized;

static void timer_handler(void *p_context);

// Initializes the LED driver, both control modules and their shared timer.
bool lc_init(void) {
    if (initialized) return false;

    if (!leds_pwm_init()) return false;

    leds_pwm_set_yellow_brightness(0);

    hsv_init();
    yellow_init();

    if (app_timer_create(
            &control_timer,
            APP_TIMER_MODE_REPEATED,
            timer_handler) != NRF_SUCCESS)
        return false;

    initialized = true;

    if (app_timer_start(
            control_timer,
            APP_TIMER_TICKS(CONTROL_TIMER_INTERVAL_MS),
            NULL) != NRF_SUCCESS) {
        initialized = false;
        return false;
    }

    return true;
}

// Forward RGB values and the validation result from the PWM driver.
color_parameter_t lc_set_rgb(uint16_t red, uint16_t green, uint16_t blue) {
    return leds_pwm_set_rgb(red, green, blue);
}

// Forward HSV values and the validation result from the PWM driver.
color_parameter_t lc_set_hsv(uint16_t hue, uint16_t saturation, uint16_t value) {
    return leds_pwm_set_hsv(hue, saturation, value);
}

// Reads the current HSV color from the PWM driver's cached HSV values.
void lc_get_hsv(
    uint16_t *hue,
    uint8_t *saturation,
    uint8_t *value) {
    leds_pwm_get_hsv(hue, saturation, value);
}

// Starts changing the selected HSV parameter, or resumes it if paused.
void lc_start_hsv_change(lc_change_parameter_t parameter) {
    if (!initialized) return;

    hsv_start(parameter);
}

// Pauses the active HSV parameter change without resetting its progress.
void lc_stop_hsv_change(void) {
    hsv_stop();
}

// Selects the yellow LED indication pattern.
bool lc_set_yellow_pattern(lc_yellow_pattern_t pattern) {
    if (!initialized) return false;

    return yellow_set_pattern(pattern);
}

// Updates both control modules using one timestamp for a consistent time base.
static void timer_handler(void *p_context) {
    uint32_t now = app_timer_cnt_get();

    (void)p_context;

    hsv_process(now);
    yellow_process(now);
}
