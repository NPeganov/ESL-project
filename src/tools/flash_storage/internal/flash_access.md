# flash_access

## Назначение

`flash_access` — минимальная обёртка над nRF NVMC для чтения 32-bit words,
программирования слов и стирания страницы.

## API

```c
uint32_t flash_read_word(uint32_t address);
bool flash_write_word(uint32_t address, uint32_t value);
bool flash_erase_page(uint32_t address);
```

Чтение выполняется напрямую через memory-mapped address. Перед записью
`flash_write_word()` вызывает `nrfx_nvmc_word_writable_check()`; если
программирование невозможно без erase, возвращает false. После
`nrfx_nvmc_word_write()` ждёт завершения NVMC. Erase делегируется
`nrfx_nvmc_page_erase()`.

## Зависимости

Использует `nrfx_nvmc` SDK API. Вызывается только внутренними модулями
Flash Storage. Адреса и порядок записи определяются
[storage_layout](storage_layout.md) и [page_rotation](page_rotation.md).
