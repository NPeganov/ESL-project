#ifndef _PAGE_LOADER_H_
#define _PAGE_LOADER_H_

#include "storage_state.h"

// Scan the active page and rebuild the RAM index from committed records.
flash_storage_result_t load_page(storage_state_t *storage);

#endif
