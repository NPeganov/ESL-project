#ifndef _FLASH_STORAGE_H_
#define _FLASH_STORAGE_H_

#include <stdint.h>

#define FLASH_STORAGE_MAX_KEYS 12
#define FLASH_STORAGE_MAX_DATA_SIZE 1024

typedef enum {
    FLASH_STORAGE_SUCCESS,             // Operation completed successfully.
    FLASH_STORAGE_NOT_FOUND,           // No value exists for the requested key.
    FLASH_STORAGE_INVALID_KEY,          // Key zero is reserved.
    FLASH_STORAGE_INVALID_SIZE,         // Data size is out of range.
    FLASH_STORAGE_INVALID_ARGUMENT,    // A required pointer argument is null.
    FLASH_STORAGE_BUFFER_TOO_SMALL,     // Read buffer is too small.
    FLASH_STORAGE_TOO_MANY_KEYS,       // The RAM index cannot hold another key.
    FLASH_STORAGE_NO_SPACE,             // Compacted data exceeds page capacity.
    FLASH_STORAGE_NOT_INITIALIZED,      // Initialization has not completed.
    FLASH_STORAGE_ERROR                 // Flash access or consistency failed.
} flash_storage_result_t;

// Initialize the two-page storage and rebuild its RAM index.
flash_storage_result_t flash_storage_init(void);

// Read the latest value for a key.
// data_size receives the stored size; buffer_size is the capacity of data.
flash_storage_result_t flash_storage_read(
    uint16_t key,
    void *data,
    uint16_t buffer_size,
    uint16_t *data_size
);

// Append a new value for a key; each version may have a different data size.
flash_storage_result_t flash_storage_write(
    uint16_t key, const void *data, uint16_t data_size);

#endif
