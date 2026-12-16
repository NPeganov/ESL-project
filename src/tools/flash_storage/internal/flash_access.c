#include <stdbool.h>
#include <stdint.h>

#include "nrfx_nvmc.h"

#include "flash_access.h"

// Read one word from memory-mapped flash.
uint32_t flash_read_word(uint32_t address) {
    return *(uint32_t const *)address;
}

// Program one erased flash word and wait for NVMC completion.
bool flash_write_word(uint32_t address, uint32_t value) {
    // Reject writes that cannot be performed without erasing the word.
    if (!nrfx_nvmc_word_writable_check(address, value))
        return false;

    // Start programming and wait until NVMC finishes.
    nrfx_nvmc_word_write(address, value);
    while (!nrfx_nvmc_write_done_check());

    return true;
}

// Erase the flash page containing the given address.
bool flash_erase_page(uint32_t address) {
    return nrfx_nvmc_page_erase(address) == NRFX_SUCCESS;
}
