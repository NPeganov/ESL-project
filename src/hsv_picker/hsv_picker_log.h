#ifndef _HSV_PICKER_LOG_H_
#define _HSV_PICKER_LOG_H_

#include <stdbool.h>
#include <stdint.h>

// Log RGB and HSV colors accepted by the LED control layer.
void log_set_rgb(uint16_t red, uint16_t green, uint16_t blue);
void log_set_hsv(uint16_t hue, uint16_t saturation, uint16_t value);

// Log the newly selected input mode.
void log_mode_changed(char const * mode_name);

// Log the selected component's value when its adjustment starts or finishes.
void log_hue_change(char const * change_state, uint16_t hue);
void log_saturation_change(char const * change_state, uint8_t saturation);
void log_brightness_change(char const * change_state, uint8_t value);

// Log the save result using the original RGB or HSV input values.
void log_color_save(bool save_successful, bool is_rgb, uint16_t first_parameter, uint16_t second_parameter, uint16_t third_parameter);

#endif
