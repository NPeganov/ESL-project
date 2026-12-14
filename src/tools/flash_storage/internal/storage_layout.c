#include <stdint.h>
#include <string.h>

#include "flash_access.h"
#include "storage_layout.h"

static uint32_t align_to_word_size(uint32_t size);


// Calculate the complete size of one journal record.
uint32_t layout_record_size(uint16_t data_size) {
    return RECORD_HEADER_SIZE + align_to_word_size(data_size) +
           RECORD_COMMIT_SIZE;
}

// Check the page header and return its generation.
bool layout_page_header_is_valid(uint32_t page_address, uint32_t *generation) {
    // Both markers must match before the generation can be trusted.
    if (flash_read_word(page_address) != PAGE_HEADER_START ||
        flash_read_word(page_address + 8) != PAGE_COMMIT)
        return false;

    *generation = flash_read_word(page_address + 4);
    return true;
}

// Check whether the page tail from the given offset is erased.
bool layout_page_is_erased(uint32_t page_address, uint32_t start_offset) {
    // Stop at the first programmed word in the page tail.
    for (; start_offset < PAGE_SIZE; start_offset += WORD_SIZE) {
        if (flash_read_word(page_address + start_offset) != UINT32_MAX)
            return false;
    }

    return true;
}

// Write one complete record. The commit word is always programmed last.
flash_storage_result_t layout_write_record(
    uint32_t page_address, uint32_t offset, uint16_t key,
    const void *data, uint16_t size, uint32_t *data_address) {
    uint32_t record_address = page_address + offset;
    uint32_t padded_size = align_to_word_size(size);
    uint32_t record_metadata = ((uint32_t)size << 16) | key;
    uint32_t record_commit_address =
        record_address + RECORD_HEADER_SIZE + padded_size;
    uint32_t value;

    // Write the record marker and metadata before its payload.
    if (!flash_write_word(record_address, RECORD_START) ||
        !flash_write_word(record_address + 4, record_metadata))
        return FLASH_STORAGE_ERROR;

    // Program the payload in words, padding the final word with erased bytes.
    for (uint32_t i = 0; i < padded_size; i += WORD_SIZE) {
        value = UINT32_MAX;

        if (i < size) {
            uint32_t remaining = size - i;
            uint32_t copy_size = remaining;

            if (copy_size > WORD_SIZE)
                copy_size = WORD_SIZE;

            memcpy(&value, (uint8_t const *)data + i, copy_size);
        }

        if (!flash_write_word(record_address + RECORD_HEADER_SIZE + i, value))
            return FLASH_STORAGE_ERROR;
    }

    // Mark the record committed only after its complete payload is written.
    if (!flash_write_word(record_commit_address, RECORD_COMMIT))
        return FLASH_STORAGE_ERROR;

    *data_address = record_address + RECORD_HEADER_SIZE;
    return FLASH_STORAGE_SUCCESS;
}

// Round a data size up to the NVMC word size.
static uint32_t align_to_word_size(uint32_t size) {
    return (size + WORD_SIZE - 1) & ~(WORD_SIZE - 1);
}
