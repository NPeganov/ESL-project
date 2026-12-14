#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/usb_logger/usb_logger.h"
#include "tools/flash_storage/flash_storage.h"
#include "tools/common_utils/utf8_support.h"
#include "hsv_picker/colors_collection/colors_collection.h"
#include "hsv_picker/hsv_picker_state.h"

#include "colors_collection_test.h"

#define TEST_COLLECTION_KEY 2
#define TEST_UNKNOWN_KEY 0x7F10
#define TEST_UNKNOWN_DATA_SIZE 16
#define TEST_LEGACY_FIRST_KEY 0x7F01
#define TEST_LEGACY_KEY_COUNT 7

typedef struct {
    uint16_t key;
    uint16_t size;
    uint32_t checksum;
} test_key_snapshot_t;

static bool check_cc_result(cc_result_t result, cc_result_t expected,
                            char const *test_name);
static bool check_storage_result(flash_storage_result_t result,
                                 flash_storage_result_t expected,
                                 char const *test_name);
static uint32_t calculate_checksum(uint8_t const *data, uint16_t size);
static bool capture_unknown_keys(test_key_snapshot_t *snapshots,
                                 uint8_t *count);
static bool check_unknown_keys(test_key_snapshot_t const *snapshots,
                               uint8_t count);
static bool check_utf8_sequence(uint8_t const *text, size_t remaining,
                                bool expected_valid, size_t expected_length);
static bool check_utf8_support(void);
static bool check_collection_size(uint16_t expected_size,
                                  char const *test_name);
static bool check_collection_count(uint8_t expected_count,
                                   char const *test_name);
static bool check_picker_state(void);
static bool check_embedded_nul_rejected(void);
static bool delete_if_present(char const *name);

static bool check_cc_result(cc_result_t result, cc_result_t expected,
                            char const *test_name) {
    if (result == expected) return true;

    LOG_ERROR("Colors collection test failed: %s, result=%u expected=%u",
              test_name, (unsigned int)result, (unsigned int)expected);
    return false;
}

static bool check_storage_result(flash_storage_result_t result,
                                 flash_storage_result_t expected,
                                 char const *test_name) {
    if (result == expected) return true;

    LOG_ERROR("Flash storage test failed: %s, result=%u expected=%u",
              test_name, (unsigned int)result, (unsigned int)expected);
    return false;
}

static uint32_t calculate_checksum(uint8_t const *data, uint16_t size) {
    uint32_t checksum = 2166136261;

    for (uint16_t i = 0; i < size; i++) {
        checksum ^= data[i];
        checksum *= 16777619;
    }

    return checksum;
}

// Capture the known legacy keys and one independent unknown key.
static bool capture_unknown_keys(test_key_snapshot_t *snapshots,
                                 uint8_t *count) {
    uint8_t data[FLASH_STORAGE_MAX_DATA_SIZE];
    uint8_t unknown_data[TEST_UNKNOWN_DATA_SIZE];
    uint16_t data_size;
    flash_storage_result_t result;

    *count = 0;

    for (uint8_t i = 0; i < TEST_LEGACY_KEY_COUNT; i++) {
        uint16_t key = TEST_LEGACY_FIRST_KEY + i;

        result = flash_storage_read(key, data, sizeof(data), &data_size);
        if (result == FLASH_STORAGE_NOT_FOUND) continue;
        if (!check_storage_result(result, FLASH_STORAGE_SUCCESS,
                                  "capture legacy key"))
            return false;

        snapshots[*count].key = key;
        snapshots[*count].size = data_size;
        snapshots[*count].checksum = calculate_checksum(data, data_size);
        (*count)++;
    }

    for (uint8_t i = 0; i < TEST_UNKNOWN_DATA_SIZE; i++)
        unknown_data[i] = 0xA5 ^ i;

    result = flash_storage_read(TEST_UNKNOWN_KEY, unknown_data,
                                sizeof(unknown_data), &data_size);
    if (result == FLASH_STORAGE_NOT_FOUND) {
        if (!check_storage_result(
                flash_storage_write(TEST_UNKNOWN_KEY, unknown_data,
                                    sizeof(unknown_data)),
                FLASH_STORAGE_SUCCESS, "create unknown key"))
            return false;
    } else {
        if (!check_storage_result(result, FLASH_STORAGE_SUCCESS,
                                  "read unknown key") ||
            data_size != sizeof(unknown_data))
            return false;

        for (uint8_t i = 0; i < TEST_UNKNOWN_DATA_SIZE; i++) {
            if (unknown_data[i] != (uint8_t)(0xA5 ^ i)) {
                LOG_ERROR("Unknown storage key has unexpected data");
                return false;
            }
        }
    }

    if (*count >= TEST_LEGACY_KEY_COUNT + 1) return false;

    snapshots[*count].key = TEST_UNKNOWN_KEY;
    snapshots[*count].size = sizeof(unknown_data);
    snapshots[*count].checksum =
        calculate_checksum(unknown_data, sizeof(unknown_data));
    (*count)++;

    LOG_INFO("Captured %u unknown storage keys", (unsigned int)*count);
    return true;
}

static bool check_unknown_keys(test_key_snapshot_t const *snapshots,
                               uint8_t count) {
    uint8_t data[FLASH_STORAGE_MAX_DATA_SIZE];
    uint16_t data_size;

    for (uint8_t i = 0; i < count; i++) {
        if (!check_storage_result(
                flash_storage_read(snapshots[i].key, data, sizeof(data),
                                   &data_size),
                FLASH_STORAGE_SUCCESS, "verify unknown key"))
            return false;

        if (data_size != snapshots[i].size ||
            calculate_checksum(data, data_size) != snapshots[i].checksum) {
            LOG_ERROR("Unknown storage key 0x%04X changed",
                      (unsigned int)snapshots[i].key);
            return false;
        }
    }

    LOG_INFO("Unknown storage keys preserved");
    return true;
}

static bool check_utf8_sequence(uint8_t const *text, size_t remaining,
                                bool expected_valid, size_t expected_length) {
    size_t sequence_length = 0;
    bool valid = utf8_sequence_is_valid(text, remaining, &sequence_length);

    return valid == expected_valid &&
           (!valid || sequence_length == expected_length);
}

static bool check_utf8_support(void) {
    uint8_t ascii[] = {0x41};
    uint8_t cyrillic[] = {0xD0, 0x90};
    uint8_t euro[] = {0xE2, 0x82, 0xAC};
    uint8_t emoji[] = {0xF0, 0x9F, 0x8C, 0x8D};
    uint8_t continuation[] = {0x80};
    uint8_t overlong[] = {0xC0, 0x80};
    uint8_t invalid_e0[] = {0xE0, 0xC0, 0x80};
    uint8_t invalid_ed[] = {0xED, 0x7F, 0x80};
    uint8_t invalid_f0[] = {0xF0, 0xC0, 0x80, 0x80};
    uint8_t truncated[] = {0xD0};
    uint8_t surrogate[] = {0xED, 0xA0, 0x80};
    uint8_t out_of_range[] = {0xF4, 0x90, 0x80, 0x80};
    char normalized[32];
    char const sample[] = "Aя€🌍B";

    if (!check_utf8_sequence(ascii, sizeof(ascii), true, 1) ||
        !check_utf8_sequence(cyrillic, sizeof(cyrillic), true, 2) ||
        !check_utf8_sequence(euro, sizeof(euro), true, 3) ||
        !check_utf8_sequence(emoji, sizeof(emoji), true, 4) ||
        !check_utf8_sequence(continuation, sizeof(continuation), false, 0) ||
        !check_utf8_sequence(overlong, sizeof(overlong), false, 0) ||
        !check_utf8_sequence(invalid_e0, sizeof(invalid_e0), false, 0) ||
        !check_utf8_sequence(invalid_ed, sizeof(invalid_ed), false, 0) ||
        !check_utf8_sequence(invalid_f0, sizeof(invalid_f0), false, 0) ||
        !check_utf8_sequence(truncated, sizeof(truncated), false, 0) ||
        !check_utf8_sequence(surrogate, sizeof(surrogate), false, 0) ||
        !check_utf8_sequence(out_of_range, sizeof(out_of_range), false, 0)) {
        LOG_ERROR("UTF-8 sequence validation failed");
        return false;
    }

    if (!utf8_to_lowercase("HELLO АЯ Ё", normalized, sizeof(normalized)) ||
        strcmp(normalized, "hello ая ё") != 0 ||
        utf8_to_lowercase("HELLO", normalized, 4)) {
        LOG_ERROR("UTF-8 lowercase conversion failed");
        return false;
    }

    if (utf8_get_next_char_size(&sample[0]) != 1 ||
        utf8_get_next_char_size(&sample[1]) != 2 ||
        utf8_get_next_char_size(&sample[3]) != 3 ||
        utf8_get_next_char_size(&sample[6]) != 4 ||
        utf8_get_next_char_size(&sample[10]) != 1 ||
        utf8_get_next_char_size("") != 0 ||
        utf8_get_next_char_size(NULL) != 0 ||
        utf8_get_previous_char_size(sample, 1) != 1 ||
        utf8_get_previous_char_size(sample, 3) != 2 ||
        utf8_get_previous_char_size(sample, 6) != 3 ||
        utf8_get_previous_char_size(sample, 10) != 4 ||
        utf8_get_previous_char_size(sample, 11) != 1 ||
        utf8_get_previous_char_size(sample, 0) != 0 ||
        utf8_count_characters(sample, 0, sizeof(sample) - 1) != 5 ||
        utf8_count_characters(NULL, 0, 1) != 0 ||
        utf8_count_characters(sample, 2, 1) != 0) {
        LOG_ERROR("UTF-8 character boundary test failed");
        return false;
    }

    LOG_INFO("UTF-8 support test passed");
    return true;
}

static bool check_collection_size(uint16_t expected_size,
                                  char const *test_name) {
    uint8_t data[FLASH_STORAGE_MAX_DATA_SIZE];
    uint16_t data_size;

    if (!check_storage_result(
            flash_storage_read(TEST_COLLECTION_KEY, data, sizeof(data),
                               &data_size),
            FLASH_STORAGE_SUCCESS, test_name))
        return false;

    if (data_size != expected_size) {
        LOG_ERROR("Collection size mismatch: %s, got=%u expected=%u",
                  test_name, (unsigned int)data_size,
                  (unsigned int)expected_size);
        return false;
    }

    return true;
}

static bool check_collection_count(uint8_t expected_count,
                                   char const *test_name) {
    uint8_t count;

    if (!check_cc_result(cc_get_color_count(&count), CC_SUCCESS, test_name))
        return false;

    if (count != expected_count) {
        LOG_ERROR("Collection count mismatch: %s, got=%u expected=%u",
                  test_name, (unsigned int)count,
                  (unsigned int)expected_count);
        return false;
    }

    return true;
}

static bool check_picker_state(void) {
    color_hsv_t first = {20, 30, 40};
    color_hsv_t expected = {210, 75, 60};
    color_hsv_t actual;
    picker_state_result_t result = picker_state_load(&actual);

    if (result != PICKER_STATE_SUCCESS &&
        result != PICKER_STATE_NOT_FOUND) {
        LOG_ERROR("HSV Picker state load failed");
        return false;
    }

    if (!picker_state_schedule_save(&first) ||
        !picker_state_schedule_save(&expected) ||
        !picker_state_process()) {
        LOG_ERROR("HSV Picker state save failed");
        return false;
    }

    if (picker_state_load(&actual) != PICKER_STATE_SUCCESS ||
        actual.hue != expected.hue ||
        actual.saturation != expected.saturation ||
        actual.value != expected.value) {
        LOG_ERROR("HSV Picker state persistence failed");
        return false;
    }

    LOG_INFO("HSV Picker state test passed");
    return true;
}

// Reject embedded NUL bytes in stored names and restore the original record.
static bool check_embedded_nul_rejected(void) {
    uint8_t original[FLASH_STORAGE_MAX_DATA_SIZE];
    uint8_t invalid_record[] = {1, 3, 'a', 0, 'b', 0, 0, 100, 100};
    uint16_t original_size;

    if (!check_storage_result(
            flash_storage_read(TEST_COLLECTION_KEY, original,
                               sizeof(original), &original_size),
            FLASH_STORAGE_SUCCESS, "backup collection before corruption"))
        return false;

    if (!check_storage_result(
            flash_storage_write(TEST_COLLECTION_KEY, invalid_record,
                                sizeof(invalid_record)),
            FLASH_STORAGE_SUCCESS, "write embedded-NUL record"))
        return false;

    if (!check_cc_result(cc_init(), CC_STORAGE_ERROR,
                         "reject embedded-NUL name")) {
        LOG_ERROR("Embedded NUL name was accepted");
        return false;
    }

    if (!check_storage_result(
            flash_storage_write(TEST_COLLECTION_KEY, original, original_size),
            FLASH_STORAGE_SUCCESS, "restore collection after corruption") ||
        !check_cc_result(cc_init(), CC_SUCCESS,
                         "reload restored collection"))
        return false;

    LOG_INFO("Embedded NUL name rejected");
    return true;
}

// Remove a previous entry left by an earlier harness run.
static bool delete_if_present(char const *name) {
    cc_result_t result = cc_delete_color(name);

    if (result == CC_SUCCESS || result == CC_NOT_FOUND) return true;

    return check_cc_result(result, CC_NOT_FOUND, "remove previous entry");
}

void colors_collection_test_run(void) {
    color_hsv_t initial_color = {210, 75, 60};
    color_hsv_t green_color = {120, 100, 100};
    color_hsv_t color;
    color_hsv_t found_color;
    uint8_t count;
    color_parameter_t invalid_parameter;
    char invalid_name[] = {(char)0xD0, '\0'};
    char long_name[CC_MAX_NAME_LENGTH + 2];
    char name[CC_MAX_NAME_LENGTH + 1];
    char const *expected_names[] = {
        "red", "green", "snapshot", "красный", "ёлка"
    };
    test_key_snapshot_t snapshots[TEST_LEGACY_KEY_COUNT + 1];
    uint8_t snapshot_count;

    LOG_INFO("Colors collection test started");

    if (!check_utf8_support()) return;

    if (!check_storage_result(flash_storage_init(), FLASH_STORAGE_SUCCESS,
                              "storage initialization") ||
        !capture_unknown_keys(snapshots, &snapshot_count))
        return;

    if (!check_picker_state()) return;
    if (!check_cc_result(cc_init(), CC_SUCCESS, "collection initialization"))
        return;

    if (!delete_if_present("Red") ||
        !delete_if_present("Green") ||
        !delete_if_present("Snapshot") ||
        !delete_if_present("Красный") ||
        !delete_if_present("Ёлка") ||
        !delete_if_present("reboot_test"))
        return;

    if (!check_cc_result(
            cc_add_rgb_color("Invalid", 256, 0, 0, &invalid_parameter),
            CC_INVALID_COLOR, "reject invalid RGB") ||
        invalid_parameter != COLOR_PARAMETER_RED ||
        !check_cc_result(
            cc_add_hsv_color("Invalid", 360, 100, 100, &invalid_parameter),
            CC_INVALID_COLOR, "reject invalid HSV") ||
        invalid_parameter != COLOR_PARAMETER_HUE)
        return;

    memset(long_name, 'a', sizeof(long_name) - 1);
    long_name[sizeof(long_name) - 1] = '\0';

    if (!check_cc_result(
            cc_add_hsv_color(invalid_name, 0, 100, 100, &invalid_parameter),
            CC_INVALID_NAME, "reject truncated UTF-8 name") ||
        !check_cc_result(
            cc_add_hsv_color(long_name, 0, 100, 100, &invalid_parameter),
            CC_INVALID_NAME, "reject overlong name"))
        return;

    if (!check_cc_result(
            cc_add_rgb_color("Red", 255, 0, 0, &invalid_parameter),
            CC_SUCCESS, "add RGB color") ||
        !check_collection_size(9, "one-color size"))
        return;

    if (!check_cc_result(
            cc_add_hsv_color("Green", green_color.hue,
                             green_color.saturation, green_color.value,
                             &invalid_parameter),
            CC_SUCCESS, "add HSV color") ||
        !check_collection_size(19, "two-color size") ||
        !check_cc_result(cc_init(), CC_SUCCESS, "reload two colors") ||
        !check_collection_count(2, "two colors after reload"))
        return;

    if (!check_cc_result(
            cc_add_hsv_color("Snapshot", initial_color.hue,
                             initial_color.saturation, initial_color.value,
                             &invalid_parameter),
            CC_SUCCESS, "add current-color snapshot") ||
        !check_collection_size(32, "three-color size") ||
        !check_cc_result(cc_init(), CC_SUCCESS, "reload three colors") ||
        !check_collection_count(3, "three colors after reload"))
        return;

    if (!check_cc_result(cc_delete_color("Green"), CC_SUCCESS,
                         "delete green") ||
        !check_cc_result(cc_delete_color("Snapshot"), CC_SUCCESS,
                         "delete snapshot") ||
        !check_collection_size(9, "one-color size after deletion") ||
        !check_cc_result(cc_init(), CC_SUCCESS, "reload one color") ||
        !check_collection_count(1, "one color after reload") ||
        !check_cc_result(cc_find_color("RED", &found_color), CC_SUCCESS,
                         "find red after reload"))
        return;

    if (!check_cc_result(
            cc_add_hsv_color("Green", green_color.hue,
                             green_color.saturation, green_color.value,
                             &invalid_parameter),
            CC_SUCCESS, "restore green") ||
        !check_cc_result(
            cc_add_hsv_color("Snapshot", initial_color.hue,
                             initial_color.saturation, initial_color.value,
                             &invalid_parameter),
            CC_SUCCESS, "restore snapshot"))
        return;

    if (!check_cc_result(
            cc_add_hsv_color("Красный", green_color.hue,
                             green_color.saturation, green_color.value,
                             &invalid_parameter),
            CC_SUCCESS, "add Cyrillic name") ||
        !check_collection_size(51, "four-color size") ||
        !check_cc_result(
            cc_add_hsv_color("КРАСНЫЙ", green_color.hue,
                             green_color.saturation, green_color.value,
                             &invalid_parameter),
            CC_NAME_ALREADY_EXISTS, "reject Cyrillic duplicate") ||
        !check_cc_result(
            cc_add_hsv_color("Ёлка", green_color.hue,
                             green_color.saturation, green_color.value,
                             &invalid_parameter),
            CC_SUCCESS, "add Ё name") ||
        !check_collection_size(64, "five-color size") ||
        !check_cc_result(
            cc_add_hsv_color("ёлка", green_color.hue,
                             green_color.saturation, green_color.value,
                             &invalid_parameter),
            CC_NAME_ALREADY_EXISTS, "reject Ё duplicate"))
        return;

    if (!check_embedded_nul_rejected() ||
        !check_collection_size(64, "restored five-color size"))
        return;

    if (!check_cc_result(cc_get_color_count(&count), CC_SUCCESS,
                         "get collection size") || count != 5) {
        LOG_ERROR("Collection count is not five");
        return;
    }

    if (!check_cc_result(cc_get_color_at(0, name, 1, &color),
                         CC_BUFFER_TOO_SMALL, "reject short name buffer") ||
        !check_cc_result(
            cc_get_color_at(CC_MAX_COLORS, name, sizeof(name), &color),
            CC_INVALID_INDEX, "reject invalid index"))
        return;

    for (uint8_t i = 0; i < count; i++) {
        if (!check_cc_result(
                cc_get_color_at(i, name, sizeof(name), &color),
                CC_SUCCESS, "read collection entry"))
            return;

        if (strcmp(name, expected_names[i]) != 0) {
            LOG_ERROR("Collection entry name mismatch at index %u",
                      (unsigned int)i);
            return;
        }

        LOG_INFO("Color %u: %s, HSV=%u,%u,%u", (unsigned int)i, expected_names[i],
                 (unsigned int)color.hue, (unsigned int)color.saturation,
                 (unsigned int)color.value);
    }

    if (!check_cc_result(cc_find_color("GREEN", &found_color), CC_SUCCESS,
                         "find green") ||
        found_color.hue != green_color.hue ||
        found_color.saturation != green_color.saturation ||
        found_color.value != green_color.value ||
        !check_cc_result(cc_find_color("snapshot", &found_color), CC_SUCCESS,
                         "find snapshot") ||
        found_color.hue != initial_color.hue ||
        found_color.saturation != initial_color.saturation ||
        found_color.value != initial_color.value ||
        !check_cc_result(cc_find_color("missing", &found_color),
                         CC_NOT_FOUND, "find missing color"))
        return;

    if (!check_cc_result(cc_delete_color("snapshot"), CC_SUCCESS,
                         "delete snapshot") ||
        !check_collection_size(51, "four-color size after deletion") ||
        !check_cc_result(cc_find_color("green", &found_color), CC_SUCCESS,
                         "find green after deletion") ||
        found_color.hue != green_color.hue ||
        found_color.saturation != green_color.saturation ||
        found_color.value != green_color.value)
        return;

    {
        char const *extra_names[] = {
            "extra1", "extra2", "extra3", "extra4", "extra5", "extra6"
        };

        for (uint8_t i = 0; i < 6; i++) {
            if (!check_cc_result(
                    cc_add_hsv_color(extra_names[i], green_color.hue,
                                     green_color.saturation,
                                     green_color.value, &invalid_parameter),
                    CC_SUCCESS, "fill collection"))
                return;
        }

        if (!check_cc_result(
                cc_add_hsv_color("overflow", green_color.hue,
                                 green_color.saturation, green_color.value,
                                 &invalid_parameter),
                CC_FULL, "reject collection overflow") ||
            !check_collection_count(CC_MAX_COLORS, "maximum collection size"))
            return;

        for (uint8_t i = 0; i < 6; i++) {
            if (!check_cc_result(cc_delete_color(extra_names[i]), CC_SUCCESS,
                                 "remove temporary entry"))
                return;
        }
    }

    if (!check_collection_count(4, "final collection size")) return;

    if (picker_state_load(&color) != PICKER_STATE_SUCCESS ||
        color.hue != initial_color.hue ||
        color.saturation != initial_color.saturation ||
        color.value != initial_color.value) {
        LOG_ERROR("Collection operations changed current HSV");
        return;
    }

    if (!check_unknown_keys(snapshots, snapshot_count)) return;

    LOG_INFO("Colors collection test passed");
}
