#include <stdbool.h>
#include <stdint.h>

#include "tools/usb_logger/usb_logger.h"

#include "hsv_picker_log.h"

// Log an RGB color accepted by the LED control layer.
void log_set_rgb(uint16_t red, uint16_t green, uint16_t blue) {
    LOG_INFO("Set RGB color: R=%u G=%u B=%u",
             (unsigned int)red, (unsigned int)green, (unsigned int)blue);
}

// Log an HSV color accepted by the LED control layer.
void log_set_hsv(uint16_t hue, uint16_t saturation, uint16_t value) {
    LOG_INFO("Set HSV color: H=%u S=%u V=%u",
             (unsigned int)hue, (unsigned int)saturation, (unsigned int)value);
}

// Log the newly selected HSV Picker input mode.
void log_mode_changed(char const * mode_name) {
    LOG_INFO("HSV-picker mode changed to %s", mode_name);
}

// Log the Hue value when its adjustment starts or finishes.
void log_hue_change(char const * change_state, uint16_t hue) {
    LOG_INFO("HUE change %s at %u degrees", change_state, (unsigned int)hue);
}

// Log the Saturation value when its adjustment starts or finishes.
void log_saturation_change(char const * change_state, uint8_t saturation) {
    LOG_INFO("SATURATION change %s at %u%%", change_state, (unsigned int)saturation);
}

// Log the Brightness (HSV Value) when its adjustment starts or finishes.
void log_brightness_change(char const * change_state, uint8_t value) {
    LOG_INFO("BRIGHTNESS change %s at %u%%", change_state, (unsigned int)value);
}

// Log the save result using the original RGB or HSV input values.
void log_color_save(bool save_successful, bool is_rgb, uint16_t first_parameter, uint16_t second_parameter, uint16_t third_parameter) {
    // Report failures separately and do not emit a success message.
    if (!save_successful) {
        if (is_rgb) {
            LOG_ERROR("Failed to save RGB color: R=%u G=%u B=%u",
                      (unsigned int)first_parameter, (unsigned int)second_parameter, (unsigned int)third_parameter);
        } else {
            LOG_ERROR("Failed to save HSV color: H=%u S=%u V=%u",
                      (unsigned int)first_parameter, (unsigned int)second_parameter, (unsigned int)third_parameter);
        }
        return;
    }

    // Report the saved color in the same format in which it was supplied.
    if (is_rgb) {
        LOG_INFO("Saved RGB color: R=%u G=%u B=%u",
                 (unsigned int)first_parameter, (unsigned int)second_parameter, (unsigned int)third_parameter);
    } else {
        LOG_INFO("Saved HSV color: H=%u S=%u V=%u",
                 (unsigned int)first_parameter, (unsigned int)second_parameter, (unsigned int)third_parameter);
    }
}
