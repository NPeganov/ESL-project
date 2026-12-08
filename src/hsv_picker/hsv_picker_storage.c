#include <stdbool.h>
#include <stdint.h>

#include "app_util_platform.h"

#include "tools/common_utils/color.h"
#include "tools/flash_storage_log/flash_storage_log.h"
#include "hsv_picker_log.h"

#include "hsv_picker_storage.h"

#define HSV_MAX_HUE 359
#define HSV_MAX_SATURATION 100
#define HSV_MAX_VALUE 100
// Identify erased flash cells without matching any valid HSV value.
#define HSV_FREE_VALUE_MASK (~((uint32_t)HSV_MAX_HUE | ((uint32_t)HSV_MAX_SATURATION << 16) | ((uint32_t)HSV_MAX_VALUE << 24)))

typedef enum {
    SAVE_COLOR_RGB,
    SAVE_COLOR_HSV
} save_color_format_t;

typedef struct {
    uint32_t packed_hsv;
    save_color_format_t color_format;
    uint16_t original_parameters[3];
} color_save_request_t;

// Only the latest unprocessed save request is retained.
static volatile bool m_save_request_pending;
static color_save_request_t m_save_request;

static uint32_t pack_hsv(color_hsv_t hsv);
static void schedule_color_save(save_color_format_t color_format, uint32_t packed_hsv, uint16_t first_parameter, uint16_t second_parameter, uint16_t third_parameter);
static void process_color_save_request(color_save_request_t const * request);


// Initialize the Flash log with a marker that cannot be a valid HSV value.
bool storage_init(void) {
    return flash_storage_log_init(HSV_FREE_VALUE_MASK);
}

// Read the latest packed color, unpack its HSV components, and validate them.
bool storage_load(color_hsv_t * hsv) {
    uint32_t stored_color_data;

    if (hsv == NULL || !flash_storage_log_load(&stored_color_data)) return false;

    // Unpack the stored word using the H[15:0], S[23:16], V[31:24] layout.
    hsv->hue = (uint16_t)stored_color_data;
    hsv->saturation = (uint8_t)(stored_color_data >> 16);
    hsv->value = (uint8_t)(stored_color_data >> 24);

    // Ignore corrupted or unsupported records rather than restoring invalid values.
    if (hsv->hue > HSV_MAX_HUE ||
        hsv->saturation > HSV_MAX_SATURATION ||
        hsv->value > HSV_MAX_VALUE)
        return false;

    return true;
}

// Validate RGB, convert it to HSV for storage, and retain RGB for logging.
color_parameter_t storage_save_rgb(uint16_t red, uint16_t green, uint16_t blue) {
    color_parameter_t result = color_validate_rgb(red, green, blue);

    if (result == COLOR_PARAMETERS_OK) {
        color_rgb_t rgb;
        color_hsv_t hsv;

        // Convert only after validation guarantees that each channel fits in uint8_t.
        rgb.red = (uint8_t)red;
        rgb.green = (uint8_t)green;
        rgb.blue = (uint8_t)blue;
        hsv = color_rgb_to_hsv(rgb);

        schedule_color_save(SAVE_COLOR_RGB, pack_hsv(hsv), red, green, blue);
    }

    return result;
}

// Validate HSV input and queue its packed representation for storage.
color_parameter_t storage_save_hsv(uint16_t hue, uint16_t saturation, uint16_t value) {
    color_parameter_t result = color_validate_hsv(hue, saturation, value);

    if (result == COLOR_PARAMETERS_OK) {
        color_hsv_t hsv;

        hsv.hue = hue;
        hsv.saturation = (uint8_t)saturation;
        hsv.value = (uint8_t)value;

        schedule_color_save(SAVE_COLOR_HSV, pack_hsv(hsv), hue, saturation, value);
    }

    return result;
}

// Take the latest request atomically; perform Flash operations after leaving the critical section.
void storage_process(void) {
    bool save_request_pending;
    color_save_request_t request;

    // Copy the request and clear its flag together to avoid losing a newer request.
    CRITICAL_REGION_ENTER();
    save_request_pending = m_save_request_pending;
    request = m_save_request;
    m_save_request_pending = false;
    CRITICAL_REGION_EXIT();

    // Flash access and logging run after leaving the critical section.
    if (save_request_pending) process_color_save_request(&request);
}

// Pack Hue, Saturation, and Value into the storage word.
static uint32_t pack_hsv(color_hsv_t hsv) {
    return (uint32_t)hsv.hue |
           ((uint32_t)hsv.saturation << 16) |
           ((uint32_t)hsv.value << 24);
}

// Atomically replace the queued request; the latest color takes precedence.
static void schedule_color_save(save_color_format_t color_format, uint32_t packed_hsv, uint16_t first_parameter, uint16_t second_parameter, uint16_t third_parameter) {
    // Keep the request fields consistent if it is replaced before processing.
    CRITICAL_REGION_ENTER();
    m_save_request.packed_hsv = packed_hsv;
    m_save_request.color_format = color_format;
    m_save_request.original_parameters[0] = first_parameter;
    m_save_request.original_parameters[1] = second_parameter;
    m_save_request.original_parameters[2] = third_parameter;
    m_save_request_pending = true;
    CRITICAL_REGION_EXIT();
}

// Write the packed color to Flash and report the result in the user's input format.
static void process_color_save_request(color_save_request_t const * request) {
    bool success = flash_storage_log_save(request->packed_hsv);

    log_color_save(
        success,
        request->color_format == SAVE_COLOR_RGB,
        request->original_parameters[0],
        request->original_parameters[1],
        request->original_parameters[2]);
}
