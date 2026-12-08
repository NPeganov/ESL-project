#ifndef _HSV_PICKER_H_
#define _HSV_PICKER_H_

#include <stdbool.h>
#include <stdint.h>

#include "tools/common_utils/color.h"

// Initialize the HSV picker and all services it depends on.
// Must be called successfully before hsv_picker_start().
bool hsv_picker_init(void);

// Enable button interaction and start the picker in NO_INPUT mode.
// The yellow LED is turned off until the user selects an input mode.
void hsv_picker_start(void);

// Apply an RGB color and log it when validation succeeds.
color_parameter_t hsv_picker_set_rgb(uint16_t red, uint16_t green, uint16_t blue);

// Apply an HSV color and log it when validation succeeds.
color_parameter_t hsv_picker_set_hsv(uint16_t hue, uint16_t saturation, uint16_t value);

// Queue an RGB color for storage; return the first invalid channel, if any.
color_parameter_t hsv_picker_save_color_rgb(uint16_t red, uint16_t green, uint16_t blue);

// Queue an HSV color for storage; return the first invalid component, if any.
color_parameter_t hsv_picker_save_color_hsv(uint16_t hue, uint16_t saturation, uint16_t value);

// Process queued color saves from the main loop.
void hsv_picker_process(void);

#endif
