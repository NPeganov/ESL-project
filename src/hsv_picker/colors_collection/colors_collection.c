#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>


#include "tools/flash_storage/flash_storage.h"
#include "tools/common_utils/color.h"
#include "tools/common_utils/utf8_support.h"
#include "tools/usb_logger/usb_logger.h"

#include "colors_collection.h"

#define CC_COLLECTION_STORAGE_KEY 2
#define CC_COLLECTION_MAX_SIZE (1 + CC_MAX_COLORS * (1 + CC_MAX_NAME_LENGTH + \
                                 COLOR_HSV_DATA_SIZE))

typedef struct {
    char name[CC_MAX_NAME_LENGTH + 1]; // Normalized UTF-8 name.
    color_hsv_t color;                 // Stored color in HSV format.
} cc_entry_t;

// Named-color entries in insertion order.
static cc_entry_t m_entries[CC_MAX_COLORS];

// Number of valid entries in the collection.
static uint8_t m_entry_count;

// True after the collection has been loaded successfully.
static bool m_initialized;

static cc_result_t load_collection(cc_entry_t *entries, uint8_t *count);
static cc_result_t add_entry(char const *name, color_hsv_t const *color);
static cc_result_t save_collection(cc_entry_t const *entries, uint8_t count);
static int find_entry(cc_entry_t const *entries, uint8_t count,
                      char const *name);


// Load the collection after flash_storage has been initialized
// by the application.
cc_result_t cc_init(void) {
    cc_entry_t entries[CC_MAX_COLORS];
    uint8_t entry_count;
    cc_result_t result;

    // Keep the module unavailable until the stored collection is loaded.
    m_initialized = false;

    result = load_collection(entries, &entry_count);
    if (result != CC_SUCCESS) return result;

    memcpy(m_entries, entries, sizeof(m_entries));
    m_entry_count = entry_count;
    m_initialized = true;

    log_info("Loaded named colors: %u",
                 (unsigned int)m_entry_count);
    return CC_SUCCESS;
}

// Validate RGB values, convert them to HSV and add the named entry.
cc_result_t cc_add_rgb_color(
    char const *name, uint16_t red, uint16_t green, uint16_t blue,
    color_parameter_t *invalid_parameter) {
    if (!m_initialized) return CC_NOT_INITIALIZED;
    if (name == NULL || invalid_parameter == NULL)
        return CC_INVALID_ARGUMENT;

    *invalid_parameter = color_validate_rgb(red, green, blue);
    if (*invalid_parameter != COLOR_PARAMETERS_OK) return CC_INVALID_COLOR;

    color_rgb_t rgb;
    color_hsv_t hsv;

    rgb.red = (uint8_t)red;
    rgb.green = (uint8_t)green;
    rgb.blue = (uint8_t)blue;
    hsv = color_rgb_to_hsv(rgb);

    return add_entry(name, &hsv);
}

// Validate and add a named HSV entry.
cc_result_t cc_add_hsv_color(
    char const *name, uint16_t hue, uint16_t saturation, uint16_t value,
    color_parameter_t *invalid_parameter) {
    if (!m_initialized) return CC_NOT_INITIALIZED;
    if (name == NULL || invalid_parameter == NULL)
        return CC_INVALID_ARGUMENT;

    *invalid_parameter = color_validate_hsv(hue, saturation, value);
    if (*invalid_parameter != COLOR_PARAMETERS_OK) return CC_INVALID_COLOR;

    color_hsv_t hsv;

    hsv.hue = hue;
    hsv.saturation = (uint8_t)saturation;
    hsv.value = (uint8_t)value;

    return add_entry(name, &hsv);
}

// Persist the collection without the selected entry before changing RAM.
cc_result_t cc_delete_color(char const *name) {
    if (!m_initialized) return CC_NOT_INITIALIZED;
    if (name == NULL) return CC_INVALID_ARGUMENT;

    cc_entry_t entries[CC_MAX_COLORS];
    char normalized[CC_MAX_NAME_LENGTH + 1];
    int entry_index;
    uint8_t target_index = 0;
    cc_result_t result;

    // Normalize the requested name before searching the collection.
    if (!utf8_to_lowercase(name, normalized, sizeof(normalized)))
        return CC_INVALID_NAME;

    entry_index = find_entry(m_entries, m_entry_count, normalized);
    if (entry_index < 0) return CC_NOT_FOUND;

    // Copy every entry except the selected one, preserving insertion order.
    memset(entries, 0, sizeof(entries));

    for (uint8_t i = 0; i < m_entry_count; i++) {
        if (i == (uint8_t)entry_index) continue;
        entries[target_index++] = m_entries[i];
    }

    // Persist the compacted collection before replacing the RAM copy.
    result = save_collection(entries, target_index);
    if (result != CC_SUCCESS) return result;

    memcpy(m_entries, entries, sizeof(m_entries));
    m_entry_count = target_index;

    log_info("Deleted named color: %s (%u/%u)",
                 log_string(normalized), (unsigned int)m_entry_count,
                 (unsigned int)CC_MAX_COLORS);
    return CC_SUCCESS;
}

// Retrieve a named color without changing the active HSV Picker color.
cc_result_t cc_find_color(char const *name, color_hsv_t *color) {
    if (!m_initialized) return CC_NOT_INITIALIZED;
    if (name == NULL || color == NULL) return CC_INVALID_ARGUMENT;

    char normalized[CC_MAX_NAME_LENGTH + 1];
    int entry_index;

    // Normalize the requested name before searching the collection.
    if (!utf8_to_lowercase(name, normalized, sizeof(normalized)))
        return CC_INVALID_NAME;

    // Find the matching entry and return its stored HSV value.
    entry_index = find_entry(m_entries, m_entry_count, normalized);
    if (entry_index < 0) return CC_NOT_FOUND;

    *color = m_entries[entry_index].color;
    return CC_SUCCESS;
}

// Return the number of named colors currently stored in RAM.
cc_result_t cc_get_color_count(uint8_t *count) {
    if (!m_initialized) return CC_NOT_INITIALIZED;
    if (count == NULL) return CC_INVALID_ARGUMENT;

    *count = m_entry_count;
    return CC_SUCCESS;
}

// Copy one entry by index without truncating its name.
cc_result_t cc_get_color_at(uint8_t index, char *name,
                             uint8_t name_buffer_size, color_hsv_t *color) {
    if (!m_initialized) return CC_NOT_INITIALIZED;
    if (name == NULL || color == NULL) return CC_INVALID_ARGUMENT;
    if (index >= m_entry_count) return CC_INVALID_INDEX;

    // Check that the caller's buffer can hold the name and terminator.
    uint8_t name_length;

    name_length = strlen(m_entries[index].name);
    if (name_buffer_size <= name_length) return CC_BUFFER_TOO_SMALL;

    // Copy the complete name and its HSV value to the caller.
    memcpy(name, m_entries[index].name, name_length + 1);
    *color = m_entries[index].color;

    return CC_SUCCESS;
}

// Load and validate the variable-length records in the stored collection.
static cc_result_t load_collection(cc_entry_t *entries, uint8_t *count) {
    uint8_t data[CC_COLLECTION_MAX_SIZE];
    char normalized[CC_MAX_NAME_LENGTH + 1];
    uint16_t data_size;
    uint16_t offset = 1;
    flash_storage_result_t result;

    // A missing key represents an empty collection.
    result = flash_storage_read(CC_COLLECTION_STORAGE_KEY, data, sizeof(data),
                                &data_size);
    if (result == FLASH_STORAGE_NOT_FOUND) {
        *count = 0;
        memset(entries, 0, sizeof(cc_entry_t) * CC_MAX_COLORS);
        return CC_SUCCESS;
    }

    // Reject read errors and records outside the expected size range.
    if (result != FLASH_STORAGE_SUCCESS || data_size < 1 ||
        data_size > sizeof(data))
        return CC_STORAGE_ERROR;

    // Validate the record count before decoding its entries.
    *count = data[0];
    if (*count > CC_MAX_COLORS) return CC_STORAGE_ERROR;

    memset(entries, 0, sizeof(cc_entry_t) * CC_MAX_COLORS);

    // Decode each variable-length name followed by its fixed-size HSV value.
    for (uint8_t i = 0; i < *count; i++) {
        uint8_t name_length;

        if (offset >= data_size) return CC_STORAGE_ERROR;

        name_length = data[offset++];
        if (name_length == 0 || name_length > CC_MAX_NAME_LENGTH ||
            offset + name_length + COLOR_HSV_DATA_SIZE > data_size)
            return CC_STORAGE_ERROR;

        // Names are stored as byte strings and must not contain NUL bytes.
        for (uint8_t j = 0; j < name_length; j++) {
            if (data[offset + j] == 0) return CC_STORAGE_ERROR;
        }

        memcpy(entries[i].name, &data[offset], name_length);
        entries[i].name[name_length] = '\0';
        offset += name_length;

        if (!color_hsv_decode(&data[offset], &entries[i].color))
            return CC_STORAGE_ERROR;
        offset += COLOR_HSV_DATA_SIZE;

        // Stored names must already be normalized and unique.
        if (!utf8_to_lowercase(entries[i].name, normalized,
                               sizeof(normalized)) ||
            strcmp(normalized, entries[i].name) != 0)
            return CC_STORAGE_ERROR;

        for (uint8_t j = 0; j < i; j++) {
            if (strcmp(entries[j].name, entries[i].name) == 0)
                return CC_STORAGE_ERROR;
        }
    }

    // Allow legacy zero padding after the final decoded entry.
    for (; offset < data_size; offset++) {
        if (data[offset] != 0) return CC_STORAGE_ERROR;
    }

    return CC_SUCCESS;
}

// Serialize the collection using only the bytes occupied by its records.
static cc_result_t save_collection(cc_entry_t const *entries, uint8_t count) {
    uint8_t data[CC_COLLECTION_MAX_SIZE];
    uint16_t offset = 1;
    flash_storage_result_t result;

    // Write the entry count, then serialize each name and HSV value.
    memset(data, 0, sizeof(data));
    data[0] = count;

    for (uint8_t i = 0; i < count; i++) {
        uint8_t name_length = strlen(entries[i].name);

        // Ensure the complete record fits before writing any of its fields.
        if (name_length == 0 || name_length > CC_MAX_NAME_LENGTH ||
            offset + 1 + name_length + COLOR_HSV_DATA_SIZE > sizeof(data))
            return CC_STORAGE_ERROR;

        data[offset++] = name_length;
        memcpy(&data[offset], entries[i].name, name_length);
        offset += name_length;

        // Encode the fixed-size HSV value after the variable-length name.
        if (!color_hsv_encode(&entries[i].color, &data[offset]))
            return CC_INVALID_COLOR;
        offset += COLOR_HSV_DATA_SIZE;
    }

    // Commit only the bytes used by the serialized collection.
    result = flash_storage_write(
        CC_COLLECTION_STORAGE_KEY, data, offset);
    if (result != FLASH_STORAGE_SUCCESS) return CC_STORAGE_ERROR;

    return CC_SUCCESS;
}

// Find a normalized name in the current collection.
static int find_entry(cc_entry_t const *entries, uint8_t count,
                      char const *name) {
    for (uint8_t i = 0; i < count; i++) {
        if (strcmp(entries[i].name, name) == 0) return i;
    }

    return -1;
}

// Normalize and persist the new entry before updating RAM.
static cc_result_t add_entry(char const *name, color_hsv_t const *color) {
    cc_entry_t entries[CC_MAX_COLORS];
    char normalized[CC_MAX_NAME_LENGTH + 1];
    cc_result_t result;

    // Normalize the name before checking collection constraints.
    if (!utf8_to_lowercase(name, normalized, sizeof(normalized)))
        return CC_INVALID_NAME;

    // Reject duplicate names and additions beyond the collection limit.
    if (find_entry(m_entries, m_entry_count, normalized) >= 0)
        return CC_NAME_ALREADY_EXISTS;

    // Enforce the collection limit before preparing the updated copy.
    if (m_entry_count >= CC_MAX_COLORS) return CC_FULL;

    // Build the updated collection separately so RAM remains unchanged
    // on failure.
    memcpy(entries, m_entries, sizeof(entries));
    strcpy(entries[m_entry_count].name, normalized);
    entries[m_entry_count].color = *color;

    result = save_collection(entries, m_entry_count + 1);
    if (result != CC_SUCCESS) return result;

    memcpy(m_entries, entries, sizeof(m_entries));
    m_entry_count++;

    log_info(
        "Added named color: %s, H=%u S=%u V=%u (%u/%u)",
        log_string(normalized), (unsigned int)color->hue,
        (unsigned int)color->saturation, (unsigned int)color->value,
        (unsigned int)m_entry_count, (unsigned int)CC_MAX_COLORS);
    return CC_SUCCESS;
}
