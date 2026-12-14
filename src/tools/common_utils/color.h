#ifndef _COLOR_H_
#define _COLOR_H_

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    COLOR_PARAMETERS_OK,
    COLOR_PARAMETER_RED,
    COLOR_PARAMETER_GREEN,
    COLOR_PARAMETER_BLUE,
    COLOR_PARAMETER_HUE,
    COLOR_PARAMETER_SATURATION,
    COLOR_PARAMETER_VALUE
} color_parameter_t;

typedef struct {
    uint16_t min;
    uint16_t max;
} color_range_t;

typedef struct {
    uint8_t red;   // Red channel, 0-255
    uint8_t green; // Green channel, 0-255
    uint8_t blue;  // Blue channel, 0-255
} color_rgb_t;

typedef struct {
    uint16_t hue;        // Hue angle, 0-359 degrees
    uint8_t saturation;  // Saturation, 0-100%
    uint8_t value;       // Value (brightness), 0-100%
} color_hsv_t;

#define COLOR_HSV_DATA_SIZE 4

// Validate RGB channels in red, green, blue order.
color_parameter_t color_validate_rgb(uint16_t red, uint16_t green, uint16_t
    blue);

// Validate HSV components in hue, saturation, value order.
color_parameter_t color_validate_hsv(uint16_t hue, uint16_t saturation,
    uint16_t value);

// Return the allowed range for a color parameter.
color_range_t color_get_range(color_parameter_t parameter);

// Convert a percentage (0-100) to an 8-bit channel value (0-255).
uint8_t color_percent_to_value(uint8_t percent);

// Encode HSV as H low byte, H high byte, S, V.
bool color_hsv_encode(color_hsv_t const *hsv, uint8_t *data);

// Decode and validate the four-byte HSV representation.
bool color_hsv_decode(uint8_t const *data, color_hsv_t *hsv);

// Convert between HSV and RGB color representations.
color_rgb_t color_hsv_to_rgb(color_hsv_t hsv);
color_hsv_t color_rgb_to_hsv(color_rgb_t rgb);

#endif
