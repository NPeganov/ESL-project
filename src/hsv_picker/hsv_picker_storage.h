#ifndef _HSV_PICKER_STORAGE_H_
#define _HSV_PICKER_STORAGE_H_

#include <stdbool.h>
#include <stdint.h>

#include "tools/common_utils/color.h"

// Initialize the Flash log used to persist HSV Picker colors.
bool storage_init(void);

// Load and validate the latest saved HSV color.
bool storage_load(color_hsv_t * hsv);

// Validate and queue an RGB color for storage.
color_parameter_t storage_save_rgb(uint16_t red, uint16_t green, uint16_t blue);

// Validate and queue an HSV color for storage.
color_parameter_t storage_save_hsv(uint16_t hue, uint16_t saturation, uint16_t value);

// Process the latest queued save request from the main loop.
void storage_process(void);

#endif
