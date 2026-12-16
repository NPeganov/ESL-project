#include <stdint.h>

#include "page_loader.h"
#include "flash_access.h"
#include "storage_layout.h"

typedef enum {
    RECORD_LOADED,
    RECORD_LOAD_COMPLETE,
    RECORD_LOAD_INVALID
} record_load_result_t;

static record_load_result_t load_record(
    storage_state_t *storage, uint32_t record_offset,
    uint32_t *next_record_offset);


// Load committed records and rebuild the RAM index.
flash_storage_result_t load_page(storage_state_t *storage) {
    uint32_t record_offset = PAGE_HEADER_SIZE;

    // Start rebuilding the index from the first record in the active page.
    storage->entry_count = 0;
    storage->write_offset = PAGE_SIZE;

    // Process records until the page ends or an invalid record is found.
    while (record_offset + RECORD_HEADER_SIZE <= PAGE_SIZE) {
        uint32_t next_record_offset;
        record_load_result_t result = load_record(storage, record_offset,
                                                  &next_record_offset);

        if (result == RECORD_LOAD_COMPLETE)
            return FLASH_STORAGE_SUCCESS;

        if (result == RECORD_LOAD_INVALID)
            return FLASH_STORAGE_SUCCESS;

        record_offset = next_record_offset;
    }

    // The remaining space is too small for another record header.
    storage->write_offset = PAGE_SIZE;
    return FLASH_STORAGE_SUCCESS;
}

// Load one committed record and add it to the RAM index.
static record_load_result_t load_record(
    storage_state_t *storage, uint32_t record_offset,
    uint32_t *next_record_offset) {
    uint32_t record_address = storage->active_page + record_offset;
    uint32_t record_start = flash_read_word(record_address);
    uint32_t record_metadata;
    uint16_t record_key;
    uint16_t record_size;
    uint32_t data_offset;
    uint32_t record_commit;
    int entry_index;

    // An erased word is a clean end only when the entire page tail is erased.
    if (record_start == UINT32_MAX) {
        if (layout_page_is_erased(storage->active_page, record_offset)) {
            storage->write_offset = record_offset;
            return RECORD_LOAD_COMPLETE;
        }

        return RECORD_LOAD_INVALID;
    }

    // A damaged or incomplete header ends the usable journal.
    if (record_start != RECORD_START)
        return RECORD_LOAD_INVALID;

    // Decode the key and data length stored in the record metadata.
    record_metadata = flash_read_word(record_address + 4);
    record_key = (uint16_t)record_metadata;
    record_size = (uint16_t)(record_metadata >> 16);

    if (record_key == 0 || record_size == 0 ||
        record_size > FLASH_STORAGE_MAX_DATA_SIZE)
        return RECORD_LOAD_INVALID;

    // Calculate the next record position and verify the record commit marker.
    *next_record_offset = record_offset + layout_record_size(record_size);
    if (*next_record_offset > PAGE_SIZE)
        return RECORD_LOAD_INVALID;

    record_commit = flash_read_word(storage->active_page + *next_record_offset -
                                    RECORD_COMMIT_SIZE);
    if (record_commit != RECORD_COMMIT)
        return RECORD_LOAD_INVALID;

    // Find the existing key or allocate a new index entry.
    entry_index = state_find_entry(storage, record_key);
    if (entry_index < 0) {
        if (storage->entry_count >= FLASH_STORAGE_MAX_KEYS)
            return RECORD_LOAD_INVALID;

        entry_index = storage->entry_count++;
    }

    // Point the index entry to the latest committed data for this key.
    data_offset = record_offset + RECORD_HEADER_SIZE;
    storage->entries[entry_index].key = record_key;
    storage->entries[entry_index].size = record_size;
    storage->entries[entry_index].data_address =
        storage->active_page + data_offset;

    return RECORD_LOADED;
}
