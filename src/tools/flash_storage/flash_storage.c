#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "nrfx_nvmc.h"

#include "flash_storage.h"

#define FLASH_STORAGE_PAGE_A_ADDRESS 0xDD000
#define FLASH_STORAGE_PAGE_B_ADDRESS 0xDE000
#define FLASH_STORAGE_PAGE_SIZE 4096
#define FLASH_STORAGE_WORD_SIZE sizeof(uint32_t)

#define FLASH_STORAGE_PAGE_MAGIC 0x46535047
#define FLASH_STORAGE_PAGE_COMMIT 0x50414745
#define FLASH_STORAGE_RECORD_MAGIC 0x46535243
#define FLASH_STORAGE_RECORD_COMMIT 0x52454344

#define FLASH_STORAGE_PAGE_HEADER_SIZE 12
#define FLASH_STORAGE_RECORD_HEADER_SIZE 8
#define FLASH_STORAGE_RECORD_COMMIT_SIZE 4

typedef struct {
    uint16_t key;
    uint16_t size;
    uint32_t data_address;
} storage_entry_t;

static storage_entry_t m_index[FLASH_STORAGE_MAX_KEYS];
static uint8_t m_index_count;
static uint32_t m_active_page_address;
static uint32_t m_generation;
static uint32_t m_write_offset;
static bool m_append_blocked;
static bool m_initialized;

static uint32_t align_size(uint32_t size);
static uint32_t record_size(uint16_t data_size);
static uint32_t compacted_size(uint16_t data_size, int existing_index);
static uint32_t read_word(uint32_t address);
static bool write_word(uint32_t address, uint32_t value);
static bool page_is_valid(uint32_t address, uint32_t *generation);
static bool page_is_erased(uint32_t address, uint32_t offset);
static flash_storage_result_t scan_active_page(void);
static int find_entry(uint16_t key);
static flash_storage_result_t write_record(uint32_t page_address, uint32_t offset,
                                           uint16_t key, const void *data, uint16_t size,
                                           uint32_t *data_address);
static flash_storage_result_t compact_and_write(uint16_t key, const void *data, uint16_t size,
                                                int existing_index);

// Initialize the storage or recover the most recent committed page.
flash_storage_result_t flash_storage_init(void) {
    uint32_t generation_a;
    uint32_t generation_b;
    bool valid_a;
    bool valid_b;
    uint32_t flash_size;
    uint32_t page_size;

    if (m_initialized)
        return FLASH_STORAGE_SUCCESS;

    flash_size = nrfx_nvmc_flash_size_get();
    page_size = nrfx_nvmc_flash_page_size_get();

    // Keep the reserved pages outside the application, bootloader, and DFU settings.
    if (page_size != FLASH_STORAGE_PAGE_SIZE ||
        FLASH_STORAGE_PAGE_B_ADDRESS + page_size > flash_size ||
        (FLASH_STORAGE_PAGE_A_ADDRESS % page_size) != 0 ||
        (FLASH_STORAGE_PAGE_B_ADDRESS % page_size) != 0)
        return FLASH_STORAGE_ERROR;

    valid_a = page_is_valid(FLASH_STORAGE_PAGE_A_ADDRESS, &generation_a);
    valid_b = page_is_valid(FLASH_STORAGE_PAGE_B_ADDRESS, &generation_b);

    if (valid_a && valid_b) {
        if ((int32_t)(generation_b - generation_a) > 0) {
            m_active_page_address = FLASH_STORAGE_PAGE_B_ADDRESS;
            m_generation = generation_b;
        } else {
            m_active_page_address = FLASH_STORAGE_PAGE_A_ADDRESS;
            m_generation = generation_a;
        }
    } else if (valid_a) {
        m_active_page_address = FLASH_STORAGE_PAGE_A_ADDRESS;
        m_generation = generation_a;
    } else if (valid_b) {
        m_active_page_address = FLASH_STORAGE_PAGE_B_ADDRESS;
        m_generation = generation_b;
    } else {
        // Neither page contains a committed storage image.
        if (nrfx_nvmc_page_erase(FLASH_STORAGE_PAGE_A_ADDRESS) != NRFX_SUCCESS ||
            !write_word(FLASH_STORAGE_PAGE_A_ADDRESS, FLASH_STORAGE_PAGE_MAGIC) ||
            !write_word(FLASH_STORAGE_PAGE_A_ADDRESS + 4, 0) ||
            !write_word(FLASH_STORAGE_PAGE_A_ADDRESS + 8, FLASH_STORAGE_PAGE_COMMIT))
            return FLASH_STORAGE_ERROR;

        m_active_page_address = FLASH_STORAGE_PAGE_A_ADDRESS;
        m_generation = 0;
    }

    if (scan_active_page() != FLASH_STORAGE_SUCCESS)
        return FLASH_STORAGE_ERROR;

    m_initialized = true;

    return FLASH_STORAGE_SUCCESS;
}

// Read the latest committed value for a key.
flash_storage_result_t flash_storage_read(uint16_t key, void *data,
                                          uint16_t buffer_size, uint16_t *data_size) {
    int index;

    if (!m_initialized)
        return FLASH_STORAGE_NOT_INITIALIZED;

    if (key == 0)
        return FLASH_STORAGE_INVALID_KEY;

    if (data == NULL || data_size == NULL)
        return FLASH_STORAGE_INVALID_ARGUMENT;

    *data_size = 0;
    index = find_entry(key);
    if (index < 0)
        return FLASH_STORAGE_NOT_FOUND;

    *data_size = m_index[index].size;

    if (buffer_size < m_index[index].size)
        return FLASH_STORAGE_BUFFER_TOO_SMALL;

    memcpy(data, (void const *)m_index[index].data_address, m_index[index].size);

    return FLASH_STORAGE_SUCCESS;
}

// Append a new version of a key and update the RAM index after its commit word.
flash_storage_result_t flash_storage_write(uint16_t key, const void *data, uint16_t data_size) {
    int index;
    uint32_t data_address;
    flash_storage_result_t result;

    if (!m_initialized)
        return FLASH_STORAGE_NOT_INITIALIZED;

    if (key == 0)
        return FLASH_STORAGE_INVALID_KEY;

    if (data == NULL)
        return FLASH_STORAGE_INVALID_ARGUMENT;

    if (data_size == 0 || data_size > FLASH_STORAGE_MAX_DATA_SIZE)
        return FLASH_STORAGE_INVALID_SIZE;

    index = find_entry(key);

    if (index < 0 && m_index_count >= FLASH_STORAGE_MAX_KEYS)
        return FLASH_STORAGE_TOO_MANY_KEYS;

    if (index >= 0 && m_index[index].size != data_size)
        return FLASH_STORAGE_SIZE_MISMATCH;

    // Do not accept data that would make a future compacted image too large.
    if (compacted_size(data_size, index) > FLASH_STORAGE_PAGE_SIZE)
        return FLASH_STORAGE_NO_SPACE;

    if (!m_append_blocked &&
        record_size(data_size) <= FLASH_STORAGE_PAGE_SIZE - m_write_offset) {
        result = write_record(m_active_page_address, m_write_offset, key, data, data_size,
                              &data_address);

        if (result != FLASH_STORAGE_SUCCESS) {
            m_append_blocked = true;
            m_write_offset = FLASH_STORAGE_PAGE_SIZE;
            return result;
        }

        if (index < 0)
            index = m_index_count++;

        m_index[index].key = key;
        m_index[index].size = data_size;
        m_index[index].data_address = data_address;
        m_write_offset += record_size(data_size);

        return FLASH_STORAGE_SUCCESS;
    }

    return compact_and_write(key, data, data_size, index);
}
// Round a data size up to the NVMC word size.
static uint32_t align_size(uint32_t size) {
    return (size + FLASH_STORAGE_WORD_SIZE - 1) & ~(FLASH_STORAGE_WORD_SIZE - 1);
}

// Calculate the complete size of one journal record.
static uint32_t record_size(uint16_t data_size) {
    return FLASH_STORAGE_RECORD_HEADER_SIZE + align_size(data_size) +
           FLASH_STORAGE_RECORD_COMMIT_SIZE;
}

// Calculate the size of the latest-value image after replacing or adding a key.
static uint32_t compacted_size(uint16_t data_size, int existing_index) {
    uint32_t size = FLASH_STORAGE_PAGE_HEADER_SIZE + record_size(data_size);

    for (uint8_t i = 0; i < m_index_count; i++) {
        if ((int)i == existing_index)
            continue;

        size += record_size(m_index[i].size);
    }

    return size;
}

// Read one word from memory-mapped flash.
static uint32_t read_word(uint32_t address) {
    return *(uint32_t const *)address;
}

// Program one erased flash word and wait for NVMC completion.
static bool write_word(uint32_t address, uint32_t value) {
    if (!nrfx_nvmc_word_writable_check(address, value))
        return false;

    nrfx_nvmc_word_write(address, value);

    while (!nrfx_nvmc_write_done_check());

    return true;
}

// Check the page header and return its generation.
static bool page_is_valid(uint32_t address, uint32_t *generation) {
    if (read_word(address) != FLASH_STORAGE_PAGE_MAGIC ||
        read_word(address + 8) != FLASH_STORAGE_PAGE_COMMIT)
        return false;

    *generation = read_word(address + 4);

    return true;
}

// Check whether every word from the given offset to the end of the page is erased.
static bool page_is_erased(uint32_t address, uint32_t offset) {
    for (; offset < FLASH_STORAGE_PAGE_SIZE; offset += FLASH_STORAGE_WORD_SIZE) {
        if (read_word(address + offset) != UINT32_MAX)
            return false;
    }

    return true;
}

// Find a key in the RAM index.
static int find_entry(uint16_t key) {
    for (uint8_t i = 0; i < m_index_count; i++) {
        if (m_index[i].key == key)
            return i;
    }

    return -1;
}

// Scan committed records and rebuild the index.
static flash_storage_result_t scan_active_page(void) {
    uint32_t offset = FLASH_STORAGE_PAGE_HEADER_SIZE;

    m_index_count = 0;
    m_append_blocked = false;

    while (offset + FLASH_STORAGE_RECORD_HEADER_SIZE <= FLASH_STORAGE_PAGE_SIZE) {
        uint32_t address = m_active_page_address + offset;
        uint32_t magic = read_word(address);
        uint32_t metadata;
        uint16_t key;
        uint16_t size;
        uint32_t data_offset;
        uint32_t next_offset;
        uint32_t commit;
        int index;

        if (magic == UINT32_MAX) {
            if (page_is_erased(m_active_page_address, offset)) {
                m_write_offset = offset;
                return FLASH_STORAGE_SUCCESS;
            }

            m_append_blocked = true;
            m_write_offset = FLASH_STORAGE_PAGE_SIZE;
            return FLASH_STORAGE_SUCCESS;
        }

        // A damaged or incomplete header ends the appendable part of the journal.
        if (magic != FLASH_STORAGE_RECORD_MAGIC) {
            m_append_blocked = true;
            m_write_offset = FLASH_STORAGE_PAGE_SIZE;
            return FLASH_STORAGE_SUCCESS;
        }

        metadata = read_word(address + 4);
        key = (uint16_t)metadata;
        size = (uint16_t)(metadata >> 16);

        if (key == 0 || size == 0 || size > FLASH_STORAGE_MAX_DATA_SIZE) {
            m_append_blocked = true;
            m_write_offset = FLASH_STORAGE_PAGE_SIZE;
            return FLASH_STORAGE_SUCCESS;
        }

        data_offset = offset + FLASH_STORAGE_RECORD_HEADER_SIZE;
        next_offset = offset + record_size(size);

        if (next_offset > FLASH_STORAGE_PAGE_SIZE) {
            m_append_blocked = true;
            m_write_offset = FLASH_STORAGE_PAGE_SIZE;
            return FLASH_STORAGE_SUCCESS;
        }

        commit = read_word(m_active_page_address + next_offset - FLASH_STORAGE_RECORD_COMMIT_SIZE);

        // An interrupted record is ignored; the rest of this page is never appended to.
        if (commit != FLASH_STORAGE_RECORD_COMMIT) {
            m_append_blocked = true;
            m_write_offset = FLASH_STORAGE_PAGE_SIZE;
            return FLASH_STORAGE_SUCCESS;
        }

        index = find_entry(key);
        if (index < 0) {
            if (m_index_count >= FLASH_STORAGE_MAX_KEYS)
                return FLASH_STORAGE_ERROR;

            index = m_index_count++;
        } else if (m_index[index].size != size) {
            return FLASH_STORAGE_ERROR;
        }

        m_index[index].key = key;
        m_index[index].size = size;
        m_index[index].data_address = m_active_page_address + data_offset;

        offset = next_offset;
    }

    m_write_offset = offset;
    return FLASH_STORAGE_SUCCESS;
}

// Write one complete record. The commit word is always programmed last.
static flash_storage_result_t write_record(uint32_t page_address, uint32_t offset,
                                           uint16_t key, const void *data, uint16_t size,
                                           uint32_t *data_address) {
    uint32_t address = page_address + offset;
    uint32_t padded_size = align_size(size);
    uint32_t metadata = ((uint32_t)size << 16) | key;
    uint32_t commit_address = address + FLASH_STORAGE_RECORD_HEADER_SIZE + padded_size;
    uint32_t value;

    if (!write_word(address, FLASH_STORAGE_RECORD_MAGIC) ||
        !write_word(address + 4, metadata))
        return FLASH_STORAGE_ERROR;

    for (uint32_t i = 0; i < padded_size; i += FLASH_STORAGE_WORD_SIZE) {
        value = UINT32_MAX;

        if (i < size) {
            uint32_t remaining = size - i;
            uint32_t copy_size = remaining;

            if (copy_size > FLASH_STORAGE_WORD_SIZE)
                copy_size = FLASH_STORAGE_WORD_SIZE;

            memcpy(&value, (uint8_t const *)data + i, copy_size);
        }

        if (!write_word(address + FLASH_STORAGE_RECORD_HEADER_SIZE + i, value))
            return FLASH_STORAGE_ERROR;
    }

    if (!write_word(commit_address, FLASH_STORAGE_RECORD_COMMIT))
        return FLASH_STORAGE_ERROR;

    *data_address = address + FLASH_STORAGE_RECORD_HEADER_SIZE;

    return FLASH_STORAGE_SUCCESS;
}

// Move the latest values to the other page and append the requested update.
static flash_storage_result_t compact_and_write(uint16_t key, const void *data, uint16_t size,
                                                int existing_index) {
    storage_entry_t new_index[FLASH_STORAGE_MAX_KEYS];
    uint8_t new_index_count = 0;
    uint32_t target_page;
    uint32_t next_offset = FLASH_STORAGE_PAGE_HEADER_SIZE;
    uint32_t next_generation = m_generation + 1;
    uint32_t data_address;
    uint32_t required_size = compacted_size(size, existing_index);

    // Select the inactive page.
    if (m_active_page_address == FLASH_STORAGE_PAGE_A_ADDRESS)
        target_page = FLASH_STORAGE_PAGE_B_ADDRESS;
    else
        target_page = FLASH_STORAGE_PAGE_A_ADDRESS;

    // Check the complete compacted image before erasing the inactive page.
    if (required_size > FLASH_STORAGE_PAGE_SIZE)
        return FLASH_STORAGE_NO_SPACE;

    if (nrfx_nvmc_page_erase(target_page) != NRFX_SUCCESS)
        return FLASH_STORAGE_ERROR;

    if (!write_word(target_page, FLASH_STORAGE_PAGE_MAGIC) ||
        !write_word(target_page + 4, next_generation))
        return FLASH_STORAGE_ERROR;

    for (uint8_t i = 0; i < m_index_count; i++) {
        if ((int)i == existing_index)
            continue;

        if (write_record(target_page, next_offset, m_index[i].key,
                         (void const *)m_index[i].data_address, m_index[i].size,
                         &data_address) != FLASH_STORAGE_SUCCESS)
            return FLASH_STORAGE_ERROR;

        new_index[new_index_count].key = m_index[i].key;
        new_index[new_index_count].size = m_index[i].size;
        new_index[new_index_count].data_address = data_address;
        new_index_count++;
        next_offset += record_size(m_index[i].size);
    }

    if (write_record(target_page, next_offset, key, data, size, &data_address) !=
        FLASH_STORAGE_SUCCESS)
        return FLASH_STORAGE_ERROR;

    new_index[new_index_count].key = key;
    new_index[new_index_count].size = size;
    new_index[new_index_count].data_address = data_address;
    new_index_count++;
    next_offset += record_size(size);

    // The new page becomes active only after every copied record is committed.
    if (!write_word(target_page + 8, FLASH_STORAGE_PAGE_COMMIT))
        return FLASH_STORAGE_ERROR;

    memcpy(m_index, new_index, new_index_count * sizeof(storage_entry_t));
    m_index_count = new_index_count;
    m_active_page_address = target_page;
    m_generation = next_generation;
    m_write_offset = next_offset;
    m_append_blocked = false;

    return FLASH_STORAGE_SUCCESS;
}

