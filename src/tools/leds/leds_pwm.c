#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "app_util_platform.h"
#include "nrf_assert.h"
#include "pca10059.h"

#include "leds_pwm.h"
#include "hardware/pwm/pwm.h"
#include "tools/common_utils/color.h"

// Control the yellow and RGB LEDs through hardware PWM.

static bool m_initialized;             // True after successful initialization.
static color_rgb_t m_rgb;              // Current RGB color.
static color_hsv_t m_hsv;              // Current HSV color.
static uint8_t m_yellow_brightness;    // Current yellow LED brightness, percent.

// Apply the RGB channel values to the corresponding PWM channels.
static void rgb_apply(color_rgb_t rgb) {
    pwm_set(PWM_CHANNEL_1, rgb.red);
    pwm_set(PWM_CHANNEL_2, rgb.green);
    pwm_set(PWM_CHANNEL_3, rgb.blue);
}

// Initialize PWM using the active level defined by the board.
bool leds_pwm_init(void) {
    ASSERT(!m_initialized);

    pwm_polarity_t led_polarity;

    // Convert the board's active GPIO level to the corresponding PWM polarity.
    if (LEDS_ACTIVE_STATE == 0)
        led_polarity = PWM_POLARITY_ACTIVE_LOW;
    else
        led_polarity = PWM_POLARITY_ACTIVE_HIGH;

    pwm_config_t config;
    config.channels[0].pin = LED_1;
    config.channels[0].polarity = led_polarity;
    config.channels[1].pin = LED_2;
    config.channels[1].polarity = led_polarity;
    config.channels[2].pin = LED_3;
    config.channels[2].polarity = led_polarity;
    config.channels[3].pin = LED_4;
    config.channels[3].polarity = led_polarity;

    if (!pwm_init(&config)) return false;

    m_initialized = true;
    m_rgb = (color_rgb_t){ 0, 0, 0 };
    m_hsv = (color_hsv_t){ 0, 0, 0 };
    m_yellow_brightness = 0;

    return true;
}

// Set the RGB LED color and update its HSV representation.
color_parameter_t leds_pwm_set_rgb(uint16_t red, uint16_t green, uint16_t blue) {
    ASSERT(m_initialized);

    color_parameter_t result = color_validate_rgb(red, green, blue);

    // Update cached state and all PWM channels as one operation.
    if (result == COLOR_PARAMETERS_OK) {
        CRITICAL_REGION_ENTER();
        m_rgb.red = (uint8_t)red;
        m_rgb.green = (uint8_t)green;
        m_rgb.blue = (uint8_t)blue;
        m_hsv = color_rgb_to_hsv(m_rgb);
        rgb_apply(m_rgb);
        CRITICAL_REGION_EXIT();
    }

    return result;
}

// Set the RGB LED color and update its RGB representation.
color_parameter_t leds_pwm_set_hsv(uint16_t hue, uint16_t saturation, uint16_t value) {
    ASSERT(m_initialized);

    color_parameter_t result = color_validate_hsv(hue, saturation, value);

    // Update cached state and all PWM channels as one operation.
    if (result == COLOR_PARAMETERS_OK) {
        CRITICAL_REGION_ENTER();
        m_hsv.hue = hue;
        m_hsv.saturation = (uint8_t)saturation;
        m_hsv.value = (uint8_t)value;
        m_rgb = color_hsv_to_rgb(m_hsv);
        rgb_apply(m_rgb);
        CRITICAL_REGION_EXIT();
    }

    return result;
}

// Return one consistent RGB snapshot.
void leds_pwm_get_rgb(uint8_t *red, uint8_t *green, uint8_t *blue) {
    ASSERT(m_initialized);
    ASSERT(red != NULL);
    ASSERT(green != NULL);
    ASSERT(blue != NULL);

    CRITICAL_REGION_ENTER();
    *red = m_rgb.red;
    *green = m_rgb.green;
    *blue = m_rgb.blue;
    CRITICAL_REGION_EXIT();
}

// Return one consistent HSV snapshot.
void leds_pwm_get_hsv(uint16_t *hue, uint8_t *saturation, uint8_t *value) {
    ASSERT(m_initialized);
    ASSERT(hue != NULL);
    ASSERT(saturation != NULL);
    ASSERT(value != NULL);

    CRITICAL_REGION_ENTER();
    *hue = m_hsv.hue;
    *saturation = m_hsv.saturation;
    *value = m_hsv.value;
    CRITICAL_REGION_EXIT();
}

// Set the yellow LED brightness in percent.
void leds_pwm_set_yellow_brightness(uint8_t brightness) {
    ASSERT(m_initialized);
    ASSERT(brightness <= 100);

    m_yellow_brightness = brightness;
    pwm_set(PWM_CHANNEL_0, color_percent_to_value(brightness));
}

// Return the current yellow LED brightness in percent.
uint8_t leds_pwm_get_yellow_brightness(void) {
    ASSERT(m_initialized);

    return m_yellow_brightness;
}
