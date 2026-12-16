#ifndef _COLORS_COLLECTION_H_
#define _COLORS_COLLECTION_H_

#include <stdint.h>

#include "tools/common_utils/color.h"

#define CC_MAX_COLORS 10          // Maximum number of named colors.
#define CC_MAX_NAME_LENGTH 32    // Maximum UTF-8 name length in bytes.

typedef enum {
    CC_SUCCESS,
    CC_NOT_INITIALIZED,
    CC_INVALID_ARGUMENT,
    CC_INVALID_NAME,
    CC_INVALID_COLOR,
    CC_NAME_ALREADY_EXISTS,
    CC_NOT_FOUND,
    CC_FULL,
    CC_INVALID_INDEX,
    CC_BUFFER_TOO_SMALL,
    CC_STORAGE_ERROR
} cc_result_t;

// Load the colors collection from initialized flash storage.
cc_result_t cc_init(void);

// Add a named RGB color; report the first invalid channel through the output.
cc_result_t cc_add_rgb_color(
    char const *name, uint16_t red, uint16_t green, uint16_t blue,
    color_parameter_t *invalid_parameter);

// Add a named HSV color; report the first invalid component through the output.
cc_result_t cc_add_hsv_color(
    char const *name, uint16_t hue, uint16_t saturation, uint16_t value,
    color_parameter_t *invalid_parameter);

// Delete a named color from the collection.
cc_result_t cc_delete_color(char const *name);

// Retrieve a named color's HSV value without applying it.
cc_result_t cc_find_color(char const *name, color_hsv_t *color);

// Return the number of named colors currently stored.
cc_result_t cc_get_color_count(uint8_t *count);

// Copy a color name and HSV value by index; the buffer includes the NUL.
cc_result_t cc_get_color_at(
    uint8_t index, char *name, uint8_t name_buffer_size, color_hsv_t *color);

#endif
