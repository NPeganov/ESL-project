#include <stdbool.h>
#include <stdint.h>

#include "app_util_platform.h"

#include "tools/flash_storage/flash_storage.h"
#include "tools/common_utils/color.h"
#include "tools/usb_logger/usb_logger.h"

#include "hsv_picker_state.h"

#define PICKER_STATE_CURRENT_COLOR_KEY 1

// Indicates that a color is waiting to be saved.
static volatile bool m_save_pending;

// Holds the latest color requested for persistence.
static color_hsv_t m_save_color;


// Load and validate the last saved current color.
picker_state_result_t picker_state_load(color_hsv_t *hsv) {
    // Validate the output pointer before accessing flash storage.
    if (hsv == NULL) return PICKER_STATE_INVALID_ARGUMENT;

    uint8_t data[COLOR_HSV_DATA_SIZE];
    uint16_t data_size;
    flash_storage_result_t result;

    // Read the saved current color from its dedicated storage key.
    result = flash_storage_read(
        PICKER_STATE_CURRENT_COLOR_KEY, data, sizeof(data), &data_size);
    // A missing key means that no current color has been saved yet.
    if (result == FLASH_STORAGE_NOT_FOUND) return PICKER_STATE_NOT_FOUND;

    // Reject read errors and records with an unexpected size.
    if (result != FLASH_STORAGE_SUCCESS || data_size != sizeof(data))
        return PICKER_STATE_STORAGE_ERROR;

    // Decode the stored bytes and validate the HSV values.
    if (!color_hsv_decode(data, hsv))
        return PICKER_STATE_STORAGE_ERROR;

    return PICKER_STATE_SUCCESS;
}

// Queue the latest valid color for deferred flash storage.
bool picker_state_schedule_save(color_hsv_t const *hsv) {
    // Reject invalid input before updating the pending request.
    if (hsv == NULL ||
        color_validate_hsv(hsv->hue, hsv->saturation, hsv->value) !=
        COLOR_PARAMETERS_OK)
        return false;

    // Update the color and pending flag as one atomic operation.
    CRITICAL_REGION_ENTER();
    m_save_color = *hsv;
    m_save_pending = true;
    CRITICAL_REGION_EXIT();

    return true;
}

// Save the queued color to flash outside the critical section.
bool picker_state_process(void) {
    color_hsv_t hsv;
    uint8_t data[COLOR_HSV_DATA_SIZE];
    bool save_pending;
    flash_storage_result_t result;

    // Take a consistent snapshot and release the critical section early.
    CRITICAL_REGION_ENTER();
    save_pending = m_save_pending;
    hsv = m_save_color;
    m_save_pending = false;
    CRITICAL_REGION_EXIT();

    // No pending request means there is nothing to write.
    if (!save_pending) return true;

    // Encode and persist outside the critical section.
    if (!color_hsv_encode(&hsv, data)) return false;

    result = flash_storage_write(
        PICKER_STATE_CURRENT_COLOR_KEY, data, sizeof(data));
    if (result != FLASH_STORAGE_SUCCESS) {
        log_error("Failed to save HSV color: H=%u S=%u V=%u",
                      (unsigned int)hsv.hue,
                      (unsigned int)hsv.saturation,
                      (unsigned int)hsv.value);
        return false;
    }

    log_info("Saved HSV color: H=%u S=%u V=%u",
                 (unsigned int)hsv.hue,
                 (unsigned int)hsv.saturation,
                 (unsigned int)hsv.value);
    return true;
}
