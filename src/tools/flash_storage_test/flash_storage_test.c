#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "app_error.h"

#include "tools/usb_logger/usb_logger.h"
#include "tools/flash_storage/flash_storage.h"

#include "flash_storage_test.h"

#define TEST_KEY_PERSISTENT_A 0x7F01
#define TEST_KEY_PERSISTENT_B 0x7F02
#define TEST_KEY_STRESS 0x7F03
#define TEST_KEY_BOOT_COUNT 0x7F04

#define TEST_STRESS_WRITES 120

typedef struct {
    uint32_t values[8];
} test_data_t;

static bool check_result(flash_storage_result_t result, flash_storage_result_t expected,
                         char const *test_name);
static bool check_payload(uint16_t key, test_data_t const *expected, char const *test_name);
static bool prepare_payload(uint16_t key, test_data_t const *initial, char const *test_name);

// Report a failed check and stop the POC.
static bool check_result(flash_storage_result_t result, flash_storage_result_t expected,
                         char const *test_name) {
    if (result == expected)
        return true;

    LOG_ERROR("Storage test failed: %s, result=%u expected=%u",
              test_name, (unsigned int)result, (unsigned int)expected);
    APP_ERROR_HANDLER(NRF_ERROR_INTERNAL);

    return false;
}

// Read a payload and compare it with the expected value.
static bool check_payload(uint16_t key, test_data_t const *expected, char const *test_name) {
    test_data_t actual;
    uint16_t data_size = 0;

    if (!check_result(flash_storage_read(key, &actual, sizeof(actual), &data_size),
                      FLASH_STORAGE_SUCCESS, test_name))
        return false;

    if (data_size != sizeof(actual) || memcmp(&actual, expected, sizeof(actual)) != 0) {
        LOG_ERROR("Storage test failed: %s data mismatch", test_name);
        APP_ERROR_HANDLER(NRF_ERROR_INTERNAL);
        return false;
    }

    return true;
}

// Create a persistent test value on the first run, then verify it on later boots.
static bool prepare_payload(uint16_t key, test_data_t const *initial, char const *test_name) {
    test_data_t actual;
    uint16_t data_size = 0;
    flash_storage_result_t result = flash_storage_read(key, &actual, sizeof(actual), &data_size);

    if (result == FLASH_STORAGE_NOT_FOUND)
        return check_result(flash_storage_write(key, initial, sizeof(*initial)),
                            FLASH_STORAGE_SUCCESS, test_name);

    if (!check_result(result, FLASH_STORAGE_SUCCESS, test_name))
        return false;

    if (data_size != sizeof(actual) || memcmp(&actual, initial, sizeof(actual)) != 0) {
        LOG_ERROR("Storage test failed: %s persistence mismatch", test_name);
        APP_ERROR_HANDLER(NRF_ERROR_INTERNAL);
        return false;
    }

    return true;
}

// Create a large persistent value on the first run, then verify it on later boots.
static bool prepare_large_payload(uint16_t key, uint8_t const *initial) {
    uint8_t actual[FLASH_STORAGE_MAX_DATA_SIZE];
    uint16_t data_size = 0;
    flash_storage_result_t result = flash_storage_read(key, actual, sizeof(actual), &data_size);

    if (result == FLASH_STORAGE_NOT_FOUND)
        return check_result(flash_storage_write(key, initial, FLASH_STORAGE_MAX_DATA_SIZE),
                            FLASH_STORAGE_SUCCESS, "large payload write");

    if (!check_result(result, FLASH_STORAGE_SUCCESS, "large payload read"))
        return false;

    if (data_size != FLASH_STORAGE_MAX_DATA_SIZE || memcmp(actual, initial, sizeof(actual)) != 0) {
        LOG_ERROR("Storage test failed: large payload persistence mismatch");
        APP_ERROR_HANDLER(NRF_ERROR_INTERNAL);
        return false;
    }

    return true;
}

// Run storage checks once after USB logging is initialized.
void flash_storage_test_run(void) {
    test_data_t persistent_a = {{0xA0010000, 0xA0010001, 0xA0010002, 0xA0010003,
                                  0xA0010004, 0xA0010005, 0xA0010006, 0xA0010007}};
    test_data_t persistent_b = {{0xB0020000, 0xB0020001, 0xB0020002, 0xB0020003,
                                  0xB0020004, 0xB0020005, 0xB0020006, 0xB0020007}};
    test_data_t stress_data;
    uint32_t boot_count = 0;
    uint32_t stored_boot_count = 0;
    uint16_t data_size = 0;
    uint8_t small_buffer[4];
    uint8_t large_data[FLASH_STORAGE_MAX_DATA_SIZE];
    flash_storage_result_t result;

    LOG_INFO("Flash storage POC started");

    if (!check_result(flash_storage_init(), FLASH_STORAGE_SUCCESS, "initialization"))
        return;

    if (!prepare_payload(TEST_KEY_PERSISTENT_A, &persistent_a, "persistent key A") ||
        !prepare_payload(TEST_KEY_PERSISTENT_B, &persistent_b, "persistent key B"))
        return;

    // A small destination must report the required size without copying partial data.
    result = flash_storage_read(TEST_KEY_PERSISTENT_A, small_buffer, sizeof(small_buffer),
                                &data_size);
    if (!check_result(result, FLASH_STORAGE_BUFFER_TOO_SMALL, "small read buffer"))
        return;

    if (data_size != sizeof(persistent_a)) {
        LOG_ERROR("Storage test failed: incorrect required read size");
        APP_ERROR_HANDLER(NRF_ERROR_INTERNAL);
        return;
    }

    // A key keeps the size established by its first successful write.
    if (!check_result(flash_storage_write(TEST_KEY_PERSISTENT_A, small_buffer,
                                          sizeof(small_buffer)),
                      FLASH_STORAGE_SIZE_MISMATCH, "fixed data size"))
        return;

    result = flash_storage_read(TEST_KEY_BOOT_COUNT, &stored_boot_count,
                                sizeof(stored_boot_count), &data_size);
    if (result == FLASH_STORAGE_SUCCESS) {
        if (data_size != sizeof(stored_boot_count)) {
            LOG_ERROR("Storage test failed: invalid boot counter size");
            APP_ERROR_HANDLER(NRF_ERROR_INTERNAL);
            return;
        }
        boot_count = stored_boot_count;
    } else if (result != FLASH_STORAGE_NOT_FOUND) {
        check_result(result, FLASH_STORAGE_NOT_FOUND, "boot counter read");
        return;
    }

    boot_count++;
    if (!check_result(flash_storage_write(TEST_KEY_BOOT_COUNT, &boot_count, sizeof(boot_count)),
                      FLASH_STORAGE_SUCCESS, "boot counter write"))
        return;

    // Three large keys leave insufficient room for one more in a compacted page.
    for (uint32_t i = 0; i < sizeof(large_data); i++)
        large_data[i] = (uint8_t)(i ^ 0x5A);

    if (!prepare_large_payload(0x7F05, large_data) ||
        !prepare_large_payload(0x7F06, large_data) ||
        !prepare_large_payload(0x7F07, large_data))
        return;

    // Repeated updates force page rotation and compaction.
    for (uint32_t i = 0; i < TEST_STRESS_WRITES; i++) {
        for (uint32_t j = 0; j < 8; j++)
            stress_data.values[j] = (i << 16) | j;

        if (!check_result(flash_storage_write(TEST_KEY_STRESS, &stress_data, sizeof(stress_data)),
                          FLASH_STORAGE_SUCCESS, "stress write"))
            return;
    }

    if (!check_payload(TEST_KEY_PERSISTENT_A, &persistent_a, "persistent key A") ||
        !check_payload(TEST_KEY_PERSISTENT_B, &persistent_b, "persistent key B") ||
        !check_payload(TEST_KEY_STRESS, &stress_data, "latest stress value"))
        return;

    if (!check_result(flash_storage_write(0x7F08, large_data, sizeof(large_data)),
                      FLASH_STORAGE_NO_SPACE, "no-space check"))
        return;

    LOG_INFO("Flash storage POC passed; boot count=%u", (unsigned int)boot_count);
}
