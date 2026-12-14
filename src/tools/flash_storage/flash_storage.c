#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "flash_storage.h"
#include "internal/flash_access.h"
#include "internal/storage_layout.h"
#include "internal/storage_state.h"
#include "internal/page_loader.h"
#include "internal/page_rotation.h"

// Runtime state shared by the public storage operations.
static storage_state_t m_storage;


// Initialize the storage and rebuild the index from the newest page.
flash_storage_result_t flash_storage_init(void) {
    // Initialization is performed only once.
    if (m_storage.initialized)
        return FLASH_STORAGE_SUCCESS;

    uint32_t generation_a;
    uint32_t generation_b;
    bool valid_a;
    bool valid_b;

    // Check both page headers to select the newest committed page.
    valid_a = layout_page_header_is_valid(PAGE_A_ADDRESS, &generation_a);
    valid_b = layout_page_header_is_valid(PAGE_B_ADDRESS, &generation_b);

    if (valid_a && valid_b) {
        if ((int32_t)(generation_b - generation_a) > 0) {
            m_storage.active_page = PAGE_B_ADDRESS;
            m_storage.generation = generation_b;
        } else {
            m_storage.active_page = PAGE_A_ADDRESS;
            m_storage.generation = generation_a;
        }
    } else if (valid_a) {
        m_storage.active_page = PAGE_A_ADDRESS;
        m_storage.generation = generation_a;
    } else if (valid_b) {
        m_storage.active_page = PAGE_B_ADDRESS;
        m_storage.generation = generation_b;
    } else {
        // Create the initial committed page when neither page is valid.
        if (!flash_erase_page(PAGE_A_ADDRESS) ||
            !flash_write_word(PAGE_A_ADDRESS, PAGE_HEADER_START) ||
            !flash_write_word(PAGE_A_ADDRESS + 4, 0) ||
            !flash_write_word(PAGE_A_ADDRESS + 8, PAGE_COMMIT))
            return FLASH_STORAGE_ERROR;

        m_storage.active_page = PAGE_A_ADDRESS;
        m_storage.generation = 0;
    }

    // Rebuild the index from the selected page before exposing the storage API.
    if (load_page(&m_storage) != FLASH_STORAGE_SUCCESS)
        return FLASH_STORAGE_ERROR;

    m_storage.initialized = true;
    return FLASH_STORAGE_SUCCESS;
}

// Read the latest committed value for a key into the caller's buffer.
flash_storage_result_t flash_storage_read(
    uint16_t key, void *data, uint16_t buffer_size, uint16_t *data_size) {
    // Validate the storage state and request parameters.
    if (!m_storage.initialized)
        return FLASH_STORAGE_NOT_INITIALIZED;

    if (key == 0)
        return FLASH_STORAGE_INVALID_KEY;

    if (data == NULL || data_size == NULL)
        return FLASH_STORAGE_INVALID_ARGUMENT;

    int entry_index;

    // Find the latest value recorded for this key.
    *data_size = 0;
    entry_index = state_find_entry(&m_storage, key);
    if (entry_index < 0)
        return FLASH_STORAGE_NOT_FOUND;

    *data_size = m_storage.entries[entry_index].size;

    // Do not copy data when the caller's buffer is too small.
    if (buffer_size < m_storage.entries[entry_index].size)
        return FLASH_STORAGE_BUFFER_TOO_SMALL;

    memcpy(data, (void const *)m_storage.entries[entry_index].data_address,
           m_storage.entries[entry_index].size);

    return FLASH_STORAGE_SUCCESS;
}

// Append a value for a key, rotating pages when the active page is full.
flash_storage_result_t flash_storage_write(
    uint16_t key, const void *data, uint16_t data_size) {
    // Validate the storage state and write parameters.
    if (!m_storage.initialized)
        return FLASH_STORAGE_NOT_INITIALIZED;

    if (key == 0)
        return FLASH_STORAGE_INVALID_KEY;

    if (data == NULL)
        return FLASH_STORAGE_INVALID_ARGUMENT;

    if (data_size == 0 || data_size > FLASH_STORAGE_MAX_DATA_SIZE)
        return FLASH_STORAGE_INVALID_SIZE;

    int entry_index;
    uint32_t data_address;
    flash_storage_result_t result;

    // Find the existing entry so its latest value can be replaced.
    entry_index = state_find_entry(&m_storage, key);

    if (entry_index < 0 && m_storage.entry_count >= FLASH_STORAGE_MAX_KEYS)
        return FLASH_STORAGE_TOO_MANY_KEYS;

    // Ensure the latest-value image fits after a future page rotation.
    if (page_compacted_size(&m_storage, data_size, entry_index) > PAGE_SIZE)
        return FLASH_STORAGE_NO_SPACE;

    // Append directly when the active page has enough space.
    if (layout_record_size(data_size) <= PAGE_SIZE - m_storage.write_offset) {
        result = layout_write_record(
            m_storage.active_page, m_storage.write_offset, key, data,
            data_size, &data_address);

        // A failed append may program part of the page; rotate to a clean page.
        if (result != FLASH_STORAGE_SUCCESS) {
            m_storage.write_offset = PAGE_SIZE;
            return page_rotate(&m_storage, key, data, data_size, entry_index);
        }

        // Update the RAM index only after the record has been committed.
        if (entry_index < 0)
            entry_index = m_storage.entry_count++;

        m_storage.entries[entry_index].key = key;
        m_storage.entries[entry_index].size = data_size;
        m_storage.entries[entry_index].data_address = data_address;
        m_storage.write_offset += layout_record_size(data_size);

        return FLASH_STORAGE_SUCCESS;
    }

    // Compact the latest values into the other page and append this update.
    return page_rotate(&m_storage, key, data, data_size, entry_index);
}

#if ESTC_FLASH_STORAGE_POC_ENABLED
// Reset the RAM state between destructive flash-storage test scenarios.
void flash_storage_test_reset(void) {
    memset(&m_storage, 0, sizeof(m_storage));
}
#endif
