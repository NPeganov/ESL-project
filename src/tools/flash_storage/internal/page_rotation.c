#include <stdint.h>
#include <string.h>

#include "page_rotation.h"
#include "flash_access.h"
#include "storage_layout.h"

// Calculate the compacted size after replacing or adding a key.
uint32_t page_compacted_size(storage_state_t *storage, uint16_t data_size,
                             int replaced_entry_index) {
    uint32_t page_size = PAGE_HEADER_SIZE + layout_record_size(data_size);

    // Include every current entry except the one being replaced.
    for (uint8_t i = 0; i < storage->entry_count; i++) {
        if ((int)i == replaced_entry_index)
            continue;

        page_size += layout_record_size(storage->entries[i].size);
    }

    return page_size;
}

// Move the latest values to the other page and append the requested update.
flash_storage_result_t page_rotate(storage_state_t *storage, uint16_t key,
                                   const void *data, uint16_t data_size,
                                   int replaced_entry_index) {
    storage_entry_t rotated_entries[FLASH_STORAGE_MAX_KEYS];
    uint8_t rotated_entry_count = 0;
    uint32_t inactive_page;
    uint32_t write_offset = PAGE_HEADER_SIZE;
    uint32_t next_generation = storage->generation + 1;
    uint32_t record_data_address;
    uint32_t compacted_page_size = page_compacted_size(storage, data_size,
                                                       replaced_entry_index);

    // Select the page that is not currently active.
    if (storage->active_page == PAGE_A_ADDRESS)
        inactive_page = PAGE_B_ADDRESS;
    else
        inactive_page = PAGE_A_ADDRESS;

    // Check capacity before erasing the inactive page.
    if (compacted_page_size > PAGE_SIZE)
        return FLASH_STORAGE_NO_SPACE;

    if (!flash_erase_page(inactive_page))
        return FLASH_STORAGE_ERROR;

    // Write the new page header without its commit marker.
    if (!flash_write_word(inactive_page, PAGE_HEADER_START) ||
        !flash_write_word(inactive_page + 4, next_generation))
        return FLASH_STORAGE_ERROR;

    // Copy the latest values, skipping the entry replaced by this update.
    for (uint8_t i = 0; i < storage->entry_count; i++) {
        if ((int)i == replaced_entry_index)
            continue;

        if (layout_write_record(
                inactive_page, write_offset, storage->entries[i].key,
                (void const *)storage->entries[i].data_address,
                storage->entries[i].size, &record_data_address) !=
            FLASH_STORAGE_SUCCESS)
            return FLASH_STORAGE_ERROR;

        rotated_entries[rotated_entry_count].key = storage->entries[i].key;
        rotated_entries[rotated_entry_count].size = storage->entries[i].size;
        rotated_entries[rotated_entry_count].data_address = record_data_address;
        rotated_entry_count++;
        write_offset += layout_record_size(storage->entries[i].size);
    }

    // Append the requested value to the compacted page.
    if (layout_write_record(inactive_page, write_offset, key, data, data_size,
                            &record_data_address) != FLASH_STORAGE_SUCCESS)
        return FLASH_STORAGE_ERROR;

    rotated_entries[rotated_entry_count].key = key;
    rotated_entries[rotated_entry_count].size = data_size;
    rotated_entries[rotated_entry_count].data_address = record_data_address;
    rotated_entry_count++;
    write_offset += layout_record_size(data_size);

    // Commit the new page only after all its records have been committed.
    if (!flash_write_word(inactive_page + 8, PAGE_COMMIT))
        return FLASH_STORAGE_ERROR;

    // Switch the RAM state to the newly committed page.
    memcpy(storage->entries, rotated_entries,
           rotated_entry_count * sizeof(storage_entry_t));
    storage->entry_count = rotated_entry_count;
    storage->active_page = inactive_page;
    storage->generation = next_generation;
    storage->write_offset = write_offset;

    return FLASH_STORAGE_SUCCESS;
}
