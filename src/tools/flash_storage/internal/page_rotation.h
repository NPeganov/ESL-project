#ifndef _PAGE_ROTATION_H_
#define _PAGE_ROTATION_H_

#include "storage_state.h"

// Calculate the page size after compaction and the requested key update.
uint32_t page_compacted_size(storage_state_t *storage, uint16_t data_size,
                             int replaced_entry_index);

// Compact the active page into the other page and append the requested update.
flash_storage_result_t page_rotate(storage_state_t *storage, uint16_t key,
                                   const void *data, uint16_t data_size,
                                   int replaced_entry_index);

#endif
