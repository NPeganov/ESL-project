#ifndef _LEDS_CONTROL_H_
#define _LEDS_CONTROL_H_

#include <stdbool.h>
#include <stdint.h>

#include "tools/common_utils/color.h"

// HSV component whose value changes while the button is held.
typedef enum {
    LC_HUE,
    LC_SATURATION,
    LC_VALUE
} lc_change_parameter_t;

// Yellow LED indication patterns used to show the current picker mode.
typedef enum {
    LC_YELLOW_OFF,
    LC_YELLOW_SLOW_BLINK,
    LC_YELLOW_FAST_BLINK,
    LC_YELLOW_ON
} lc_yellow_pattern_t;

// Initializes the PWM driver, both control modules and the periodic timer.
// Must be called before starting HSV changes or setting an indication pattern.
// Returns false if initialization fails or has already been performed.
bool lc_init(void);

// Sets the RGB LED color. Returns COLOR_PARAMETERS_OK or the first invalid channel.
color_parameter_t lc_set_rgb(uint16_t red, uint16_t green, uint16_t blue);

// Sets the HSV LED color. Returns COLOR_PARAMETERS_OK or the first invalid component.
color_parameter_t lc_set_hsv(uint16_t hue, uint16_t saturation, uint16_t value);

// Gets the current HSV color. All output pointers must be valid.
void lc_get_hsv(
    uint16_t *hue,          // Receives hue in degrees.
    uint8_t *saturation,    // Receives saturation, 0..100.
    uint8_t *value);        // Receives value, 0..100.

// Starts changing the selected component, or resumes it if previously paused.
void lc_start_hsv_change(lc_change_parameter_t parameter);

// Pauses the active HSV change. Starting the same component resumes its progress.
void lc_stop_hsv_change(void);

// Sets the yellow LED indication pattern.
// Returns false if the module is not initialized or the pattern is invalid.
bool lc_set_yellow_pattern(lc_yellow_pattern_t pattern);

#endif
