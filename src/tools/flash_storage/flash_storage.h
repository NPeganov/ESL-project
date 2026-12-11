#ifndef _FLASH_STORAGE_H_
#define _FLASH_STORAGE_H_

#include <stdint.h>

#define FLASH_STORAGE_MAX_KEYS 8
#define FLASH_STORAGE_MAX_DATA_SIZE 1024

typedef enum {
    FLASH_STORAGE_SUCCESS,
    FLASH_STORAGE_NOT_FOUND,
    FLASH_STORAGE_INVALID_KEY,
    FLASH_STORAGE_INVALID_SIZE,
    FLASH_STORAGE_INVALID_ARGUMENT,
    FLASH_STORAGE_BUFFER_TOO_SMALL,
    FLASH_STORAGE_SIZE_MISMATCH,
    FLASH_STORAGE_TOO_MANY_KEYS,
    FLASH_STORAGE_NO_SPACE,
    FLASH_STORAGE_NOT_INITIALIZED,
    FLASH_STORAGE_ERROR
} flash_storage_result_t;

// Initialize the two-page storage and rebuild its RAM index.
flash_storage_result_t flash_storage_init(void);

// Read the latest value for a key.
// data_size receives the stored size; buffer_size may be larger than that size.
flash_storage_result_t flash_storage_read(
    uint16_t key,
    void *data,
    uint16_t buffer_size,
    uint16_t *data_size
);

// Append a new version of a key. The data size is fixed after the first write.
flash_storage_result_t flash_storage_write(uint16_t key, const void *data, uint16_t data_size);

#endif
