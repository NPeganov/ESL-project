#ifndef _HSV_PICKER_H_
#define _HSV_PICKER_H_

#include <stdbool.h>
#include <stdint.h>

#include "tools/common_utils/color.h"

// Initialize the picker and restore or initialize its current color.
// Flash storage must be initialized before this call.
bool hsv_picker_init(void);

// Enable button interaction and start the picker in NO_INPUT mode.
void hsv_picker_start(void);

// Apply an RGB or HSV color and persist the resulting current color.
color_parameter_t hsv_picker_set_rgb(
    uint16_t red, uint16_t green, uint16_t blue);
color_parameter_t hsv_picker_set_hsv(
    uint16_t hue, uint16_t saturation, uint16_t value);

// Read the current HSV color.
bool hsv_picker_get_hsv(color_hsv_t *hsv);

// Process pending color saves from the main loop.
void hsv_picker_process(void);

#endif
