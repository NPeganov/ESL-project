#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "tools/usb_logger/usb_logger.h"
#include "tools/flash_storage/flash_storage.h"
#include "tools/flash_storage/internal/flash_access.h"
#include "tools/flash_storage/internal/storage_layout.h"

#include "flash_storage_test.h"

#if ESTC_FLASH_STORAGE_POC_ENABLED

#define TEST_KEY_FIRST 0x7101
#define TEST_KEY_DAMAGED 0x7102
#define TEST_KEY_NEW 0x7103
#define TEST_KEY_PREFIX 0x7104

#define TEST_POSITIVE_KEY_FIRST 0x7201
#define TEST_POSITIVE_KEY_SECOND 0x7202
#define TEST_POSITIVE_KEY_MISSING 0x72FF

typedef enum {
    CORRUPT_START,
    CORRUPT_KEY,
    CORRUPT_ZERO_SIZE,
    CORRUPT_OVERSIZED_SIZE,
    CORRUPT_ERASED_METADATA,
    CORRUPT_COMMIT,
    CORRUPT_ERASED_START_TAIL
} record_corruption_t;

static bool check_result(
    flash_storage_result_t result, flash_storage_result_t expected,
    char const *test_name);
static bool read_test_data(uint16_t key, uint8_t const *expected_data,
                           uint16_t expected_size);
static bool test_positive_scenarios(void);
static bool erase_test_pages(void);
static bool write_page_header(uint32_t page_address, uint32_t generation);
static bool read_value(uint16_t key, uint32_t expected_value,
                       flash_storage_result_t expected_result);
static bool test_page_header_corruption(
    uint32_t damaged_page, uint32_t damaged_offset, uint32_t expected_page);
static bool test_both_page_headers_corrupted(void);
static bool test_record_corruption(
    record_corruption_t corruption, char const *test_name);
static bool test_record_corruptions(void);

// Report a failed storage operation and keep the remaining log output readable.
static bool check_result(
    flash_storage_result_t result, flash_storage_result_t expected,
    char const *test_name) {
    if (result == expected)
        return true;

    LOG_ERROR("Flash storage test failed: %s, result=%u expected=%u",
              test_name, (unsigned int)result, (unsigned int)expected);
    return false;
}

// Read a value and compare its complete payload with the expected data.
static bool read_test_data(uint16_t key, uint8_t const *expected_data,
                           uint16_t expected_size) {
    uint8_t data[16];
    uint16_t data_size = 0;

    if (!check_result(
            flash_storage_read(key, data, sizeof(data), &data_size),
            FLASH_STORAGE_SUCCESS, "read positive test data"))
        return false;

    if (data_size != expected_size ||
        memcmp(data, expected_data, expected_size) != 0) {
        LOG_ERROR("Flash storage test failed: key 0x%04X data mismatch",
                  (unsigned int)key);
        return false;
    }

    return true;
}

// Verify normal writes, overwrites, reads, and recovery after reinitialization.
static bool test_positive_scenarios(void) {
    static uint8_t const first_value[] = {
        0x10, 0x20, 0x30, 0x40
    };
    static uint8_t const second_value[] = {
        0xA1, 0xB2, 0xC3, 0xD4, 0xE5, 0xF6
    };
    static uint8_t const updated_value[] = {
        0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88
    };
    uint8_t small_buffer[2] = {0xAA, 0x55};
    uint16_t data_size = 0;

    // Reset RAM state and initialize storage from its flash contents.
    flash_storage_test_reset();
    if (!check_result(flash_storage_init(), FLASH_STORAGE_SUCCESS,
                      "positive test init"))
        return false;

    // Write two independent keys and verify their initial values.
    if (!check_result(
            flash_storage_write(TEST_POSITIVE_KEY_FIRST, first_value,
                                sizeof(first_value)),
            FLASH_STORAGE_SUCCESS, "write first positive value") ||
        !check_result(
            flash_storage_write(TEST_POSITIVE_KEY_SECOND, second_value,
                                sizeof(second_value)),
            FLASH_STORAGE_SUCCESS, "write second positive value") ||
        !read_test_data(TEST_POSITIVE_KEY_FIRST, first_value,
                        sizeof(first_value)) ||
        !read_test_data(TEST_POSITIVE_KEY_SECOND, second_value,
                        sizeof(second_value)))
        return false;

    // Overwrite one key with a different payload size.
    if (!check_result(
            flash_storage_write(TEST_POSITIVE_KEY_FIRST, updated_value,
                                sizeof(updated_value)),
            FLASH_STORAGE_SUCCESS, "overwrite positive value") ||
        !read_test_data(TEST_POSITIVE_KEY_FIRST, updated_value,
                        sizeof(updated_value)) ||
        !read_test_data(TEST_POSITIVE_KEY_SECOND, second_value,
                        sizeof(second_value)))
        return false;

    // Confirm that a short buffer is rejected without changing its contents.
    if (!check_result(
            flash_storage_read(TEST_POSITIVE_KEY_FIRST, small_buffer,
                               sizeof(small_buffer), &data_size),
            FLASH_STORAGE_BUFFER_TOO_SMALL, "small read buffer") ||
        data_size != sizeof(updated_value) ||
        small_buffer[0] != 0xAA || small_buffer[1] != 0x55) {
        LOG_ERROR("Flash storage test failed: small buffer handling");
        return false;
    }

    // A missing key must not return a stale data size.
    data_size = UINT16_MAX;
    if (!check_result(
            flash_storage_read(TEST_POSITIVE_KEY_MISSING, small_buffer,
                               sizeof(small_buffer), &data_size),
            FLASH_STORAGE_NOT_FOUND, "missing positive test key") ||
        data_size != 0) {
        LOG_ERROR("Flash storage test failed: missing key handling");
        return false;
    }

    // Rebuild the RAM index and verify that both values survive.
    flash_storage_test_reset();
    if (!check_result(flash_storage_init(), FLASH_STORAGE_SUCCESS,
                      "positive test reinit") ||
        !read_test_data(TEST_POSITIVE_KEY_FIRST, updated_value,
                        sizeof(updated_value)) ||
        !read_test_data(TEST_POSITIVE_KEY_SECOND, second_value,
                        sizeof(second_value)))
        return false;

    LOG_INFO("Flash storage positive test passed");
    usb_logger_process();
    return true;
}

// Erase both test pages and clear the module's RAM state.
static bool erase_test_pages(void) {
    flash_storage_test_reset();

    if (!flash_erase_page(PAGE_A_ADDRESS) ||
        !flash_erase_page(PAGE_B_ADDRESS)) {
        LOG_ERROR("Flash storage test failed: erase test pages");
        return false;
    }

    return true;
}

// Write a committed page header with the requested generation.
static bool write_page_header(uint32_t page_address, uint32_t generation) {
    return flash_write_word(page_address, PAGE_HEADER_START) &&
           flash_write_word(page_address + 4, generation) &&
           flash_write_word(page_address + 8, PAGE_COMMIT);
}

// Verify a key's result and, when present, its complete value.
static bool read_value(uint16_t key, uint32_t expected_value,
                       flash_storage_result_t expected_result) {
    uint32_t value = 0;
    uint16_t data_size = 0;
    flash_storage_result_t result = flash_storage_read(
        key, &value, sizeof(value), &data_size);

    if (!check_result(result, expected_result, "read key"))
        return false;

    if (expected_result == FLASH_STORAGE_SUCCESS &&
        (data_size != sizeof(value) || value != expected_value)) {
        LOG_ERROR("Flash storage test failed: key 0x%04X data mismatch",
                  (unsigned int)key);
        return false;
    }

    return true;
}

// Verify that a damaged header is ignored in favor of the other committed page.
static bool test_page_header_corruption(
    uint32_t damaged_page, uint32_t damaged_offset, uint32_t expected_page) {
    uint32_t data_address;
    uint32_t value_a = 0x11111111;
    uint32_t value_b = 0x22222222;
    uint16_t expected_key;
    uint32_t expected_value;
    uint16_t ignored_key;
    uint32_t ignored_value;

    if (!erase_test_pages() ||
        !write_page_header(PAGE_A_ADDRESS, 1) ||
        !write_page_header(PAGE_B_ADDRESS, 2))
        return false;

    if (expected_page == PAGE_A_ADDRESS) {
        expected_key = TEST_KEY_FIRST;
        expected_value = 0x11111111;
        ignored_key = TEST_KEY_DAMAGED;
        ignored_value = 0x22222222;
    } else {
        expected_key = TEST_KEY_DAMAGED;
        expected_value = 0x22222222;
        ignored_key = TEST_KEY_FIRST;
        ignored_value = 0x11111111;
    }

    if (layout_write_record(PAGE_A_ADDRESS, PAGE_HEADER_SIZE, TEST_KEY_FIRST,
                            &value_a, sizeof(value_a), &data_address) !=
            FLASH_STORAGE_SUCCESS ||
        layout_write_record(PAGE_B_ADDRESS, PAGE_HEADER_SIZE, TEST_KEY_DAMAGED,
                            &value_b, sizeof(value_b), &data_address) !=
            FLASH_STORAGE_SUCCESS)
        return false;

    // Clear bits in the selected header word to make its marker invalid.
    if (!flash_write_word(damaged_page + damaged_offset, 0))
        return false;

    if (!check_result(flash_storage_init(), FLASH_STORAGE_SUCCESS,
                      "init after header damage"))
        return false;

    if (!read_value(expected_key, expected_value, FLASH_STORAGE_SUCCESS) ||
        !read_value(ignored_key, ignored_value, FLASH_STORAGE_NOT_FOUND))
        return false;

    LOG_INFO("Page header corruption passed: page=0x%05X offset=%u",
             (unsigned int)damaged_page, (unsigned int)damaged_offset);
    usb_logger_process();
    return true;
}

// Verify that invalid page headers cause clean initialization.
static bool test_both_page_headers_corrupted(void) {
    uint32_t data_address;
    uint32_t value = 0x12345678;

    if (!erase_test_pages() ||
        !write_page_header(PAGE_A_ADDRESS, 1) ||
        !write_page_header(PAGE_B_ADDRESS, 2))
        return false;

    if (layout_write_record(
            PAGE_A_ADDRESS, PAGE_HEADER_SIZE, TEST_KEY_FIRST,
            &value, sizeof(value), &data_address) != FLASH_STORAGE_SUCCESS ||
        layout_write_record(
            PAGE_B_ADDRESS, PAGE_HEADER_SIZE, TEST_KEY_DAMAGED,
            &value, sizeof(value), &data_address) != FLASH_STORAGE_SUCCESS)
        return false;

    if (!flash_write_word(PAGE_A_ADDRESS, 0) ||
        !flash_write_word(PAGE_B_ADDRESS + 8, 0))
        return false;

    if (!check_result(flash_storage_init(), FLASH_STORAGE_SUCCESS,
                      "init with both headers damaged") ||
        !read_value(TEST_KEY_FIRST, 0, FLASH_STORAGE_NOT_FOUND) ||
        !read_value(TEST_KEY_DAMAGED, 0, FLASH_STORAGE_NOT_FOUND))
        return false;

    if (!check_result(flash_storage_write(TEST_KEY_NEW, &value, sizeof(value)),
                      FLASH_STORAGE_SUCCESS,
                      "write after both headers damaged") ||
        !read_value(TEST_KEY_NEW, value, FLASH_STORAGE_SUCCESS))
        return false;

    LOG_INFO("Both page headers corrupted passed");
    usb_logger_process();
    return true;
}

// Inject an invalid record after valid journal history and verify rotation.
static bool test_record_corruption(
    record_corruption_t corruption, char const *test_name) {
    uint32_t first_value = 0x13572468;
    uint32_t prefix_value = 0x10203040;
    uint32_t latest_value = 0x55667788;
    uint32_t new_value = 0x24681357;
    uint32_t data_address;
    uint32_t record_size = layout_record_size(sizeof(first_value));
    uint32_t corrupt_offset = PAGE_HEADER_SIZE + record_size * 3;
    uint32_t corrupt_address = PAGE_A_ADDRESS + corrupt_offset;
    uint32_t metadata;

    if (!erase_test_pages() ||
        !write_page_header(PAGE_A_ADDRESS, 10) ||
        layout_write_record(PAGE_A_ADDRESS, PAGE_HEADER_SIZE, TEST_KEY_FIRST,
                            &first_value, sizeof(first_value), &data_address) !=
            FLASH_STORAGE_SUCCESS ||
        layout_write_record(
            PAGE_A_ADDRESS, PAGE_HEADER_SIZE + record_size, TEST_KEY_PREFIX,
            &prefix_value, sizeof(prefix_value), &data_address) !=
            FLASH_STORAGE_SUCCESS ||
        layout_write_record(
            PAGE_A_ADDRESS, PAGE_HEADER_SIZE + record_size * 2, TEST_KEY_FIRST,
            &latest_value, sizeof(latest_value), &data_address) !=
            FLASH_STORAGE_SUCCESS)
        return false;

    switch (corruption) {
        case CORRUPT_START:
            if (!flash_write_word(corrupt_address, 0))
                return false;
            break;

        case CORRUPT_KEY:
            metadata = (sizeof(uint32_t) << 16);
            if (!flash_write_word(corrupt_address, RECORD_START) ||
                !flash_write_word(corrupt_address + 4, metadata))
                return false;
            break;

        case CORRUPT_ZERO_SIZE:
            metadata = TEST_KEY_DAMAGED;
            if (!flash_write_word(corrupt_address, RECORD_START) ||
                !flash_write_word(corrupt_address + 4, metadata))
                return false;
            break;

        case CORRUPT_OVERSIZED_SIZE:
            metadata = ((FLASH_STORAGE_MAX_DATA_SIZE + 1) << 16) |
                       TEST_KEY_DAMAGED;
            if (!flash_write_word(corrupt_address, RECORD_START) ||
                !flash_write_word(corrupt_address + 4, metadata))
                return false;
            break;

        case CORRUPT_ERASED_METADATA:
            if (!flash_write_word(corrupt_address, RECORD_START))
                return false;
            break;

        case CORRUPT_COMMIT:
            if (layout_write_record(
                    PAGE_A_ADDRESS, corrupt_offset, TEST_KEY_DAMAGED,
                    &first_value, sizeof(first_value), &data_address) !=
                FLASH_STORAGE_SUCCESS ||
                !flash_write_word(
                    corrupt_address + layout_record_size(sizeof(first_value)) -
                    RECORD_COMMIT_SIZE, 0))
                return false;
            break;

        case CORRUPT_ERASED_START_TAIL:
            if (!flash_write_word(corrupt_address + RECORD_HEADER_SIZE, 0))
                return false;
            break;
    }

    if (!check_result(flash_storage_init(), FLASH_STORAGE_SUCCESS,
                      "init after record damage") ||
        !read_value(TEST_KEY_FIRST, latest_value, FLASH_STORAGE_SUCCESS) ||
        !read_value(TEST_KEY_PREFIX, prefix_value, FLASH_STORAGE_SUCCESS) ||
        !read_value(TEST_KEY_DAMAGED, 0, FLASH_STORAGE_NOT_FOUND))
        return false;

    if (!check_result(
            flash_storage_write(TEST_KEY_NEW, &new_value, sizeof(new_value)),
                      FLASH_STORAGE_SUCCESS, "rotate after record damage") ||
        !read_value(TEST_KEY_FIRST, latest_value, FLASH_STORAGE_SUCCESS) ||
        !read_value(TEST_KEY_PREFIX, prefix_value, FLASH_STORAGE_SUCCESS) ||
        !read_value(TEST_KEY_NEW, new_value, FLASH_STORAGE_SUCCESS) ||
        !read_value(TEST_KEY_DAMAGED, 0, FLASH_STORAGE_NOT_FOUND))
        return false;

    // The old page remains intact until it becomes the next rotation target.
    if (flash_read_word(PAGE_A_ADDRESS) != PAGE_HEADER_START) {
        LOG_ERROR("Flash storage test failed: old page was erased too early");
        return false;
    }

    // Rebuild the RAM index to verify that the committed page survives reboot.
    flash_storage_test_reset();
    if (!check_result(flash_storage_init(), FLASH_STORAGE_SUCCESS,
                      "reinit after recovery") ||
        !read_value(TEST_KEY_FIRST, latest_value, FLASH_STORAGE_SUCCESS) ||
        !read_value(TEST_KEY_PREFIX, prefix_value, FLASH_STORAGE_SUCCESS) ||
        !read_value(TEST_KEY_NEW, new_value, FLASH_STORAGE_SUCCESS) ||
        !read_value(TEST_KEY_DAMAGED, 0, FLASH_STORAGE_NOT_FOUND))
        return false;

    LOG_INFO("Record corruption passed: %s", test_name);
    usb_logger_process();
    return true;
}

// Run every detectable record-header and commit corruption scenario.
static bool test_record_corruptions(void) {
    if (!test_record_corruption(CORRUPT_START, "record start marker") ||
        !test_record_corruption(CORRUPT_KEY, "zero key") ||
        !test_record_corruption(CORRUPT_ZERO_SIZE, "zero size") ||
        !test_record_corruption(CORRUPT_OVERSIZED_SIZE, "oversized size") ||
        !test_record_corruption(CORRUPT_ERASED_METADATA, "erased metadata") ||
        !test_record_corruption(CORRUPT_COMMIT, "missing commit") ||
        !test_record_corruption(
            CORRUPT_ERASED_START_TAIL, "erased start with programmed tail"))
        return false;

    return true;
}

// Run positive storage checks before destructive corruption scenarios.
void flash_storage_test_run(void) {
    LOG_INFO("Flash storage test started");

    if (!test_positive_scenarios()) {
        LOG_ERROR("Flash storage positive test failed");
        return;
    }

    LOG_WARNING("Destructive tests will erase both storage pages");
    usb_logger_process();
    LOG_INFO("Flash storage corruption test started");

    if (!test_page_header_corruption(PAGE_A_ADDRESS, 0, PAGE_B_ADDRESS) ||
        !test_page_header_corruption(PAGE_A_ADDRESS, 8, PAGE_B_ADDRESS) ||
        !test_page_header_corruption(PAGE_B_ADDRESS, 0, PAGE_A_ADDRESS) ||
        !test_page_header_corruption(PAGE_B_ADDRESS, 8, PAGE_A_ADDRESS) ||
        !test_both_page_headers_corrupted() ||
        !test_record_corruptions()) {
        LOG_ERROR("Flash storage corruption test failed");
        return;
    }

    LOG_INFO("Flash storage tests passed");
    LOG_WARNING("Generation and payload corruption need CRC detection");
}

#endif
