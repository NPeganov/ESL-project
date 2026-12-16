#include <stdint.h>

#include "storage_state.h"

// Find the RAM index entry associated with a key.
int state_find_entry(storage_state_t *storage, uint16_t key) {
    // Search only entries currently present in the index.
    for (uint8_t i = 0; i < storage->entry_count; i++) {
        if (storage->entries[i].key == key)
            return i;
    }

    return -1;
}
