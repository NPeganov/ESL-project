#ifndef _FLASH_ACCESS_H_
#define _FLASH_ACCESS_H_

#include <stdbool.h>
#include <stdint.h>

// Read one 32-bit word from flash.
uint32_t flash_read_word(uint32_t address);

// Program one 32-bit word; return false if the write cannot be performed.
bool flash_write_word(uint32_t address, uint32_t value);

// Erase the flash page containing the given address.
bool flash_erase_page(uint32_t address);

#endif
