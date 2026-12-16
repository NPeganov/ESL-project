#ifndef _STORAGE_LAYOUT_H_
#define _STORAGE_LAYOUT_H_

#include <stdbool.h>
#include <stdint.h>

#include "../flash_storage.h"

#define PAGE_A_ADDRESS 0xDD000
#define PAGE_B_ADDRESS 0xDE000
#define PAGE_SIZE 4096
#define WORD_SIZE sizeof(uint32_t)

#define PAGE_HEADER_START 0xA1A1A1A1
#define PAGE_COMMIT 0xC1C1C1C1
#define RECORD_START 0xB2B2B2B2
#define RECORD_COMMIT 0xD2D2D2D2

#define PAGE_HEADER_SIZE 12
#define RECORD_HEADER_SIZE 8
#define RECORD_COMMIT_SIZE 4

// Calculate a record size including alignment and its commit marker.
uint32_t layout_record_size(uint16_t data_size);

// Validate a page header and return its generation.
bool layout_page_header_is_valid(uint32_t page_address, uint32_t *generation);

// Check whether the page tail from start_offset to the end is erased.
bool layout_page_is_erased(uint32_t page_address, uint32_t start_offset);

// Write a record and return the address of its data payload.
flash_storage_result_t layout_write_record(
    uint32_t page_address, uint32_t offset, uint16_t key,
    const void *data, uint16_t size, uint32_t *data_address);

#endif
