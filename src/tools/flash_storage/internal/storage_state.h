#ifndef _STORAGE_STATE_H_
#define _STORAGE_STATE_H_

#include <stdbool.h>
#include <stdint.h>

#include "../flash_storage.h"

typedef struct {
    uint16_t key;            // Logical storage key.
    uint16_t size;           // Payload size in bytes.
    uint32_t data_address;   // Latest committed payload address.
} storage_entry_t;

typedef struct {
    storage_entry_t entries[FLASH_STORAGE_MAX_KEYS]; // Latest-value index.
    uint8_t entry_count;       // Number of entries currently in the index.
    uint32_t active_page;    // Address of the selected page.
    uint32_t generation;       // Generation number of the active page.
    uint32_t write_offset;   // PAGE_SIZE disables further appends.
    bool initialized;          // True after the storage index has been loaded.
} storage_state_t;

// Find the RAM index entry associated with a key; return -1 when absent.
int state_find_entry(storage_state_t *storage, uint16_t key);

#endif
