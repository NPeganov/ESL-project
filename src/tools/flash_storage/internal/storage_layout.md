# storage_layout

## Назначение

`storage_layout` определяет физический формат страниц и записей Flash
Storage, их маркеры, размеры и word alignment.

## Константы формата

| Параметр | Значение |
|---|---:|
| Page A | 0xDD000 |
| Page B | 0xDE000 |
| Page size | 4096 bytes |
| Word size | 4 bytes |
| Page header | 12 bytes |
| Record header | 8 bytes |
| Record commit | 4 bytes |

Page header: PAGE_HEADER_START, generation, PAGE_COMMIT.
Record: RECORD_START, metadata (size в старших 16 битах, key в младших),
payload, RECORD_COMMIT. Payload округляется вверх до четырёхбайтовой границы.

## API

```c
uint32_t layout_record_size(uint16_t data_size);
bool layout_page_header_is_valid(uint32_t page_address, uint32_t *generation);
bool layout_page_is_erased(uint32_t page_address, uint32_t start_offset);
flash_storage_result_t layout_write_record(
    uint32_t page_address, uint32_t offset, uint16_t key,
    const void *data, uint16_t size, uint32_t *data_address);
```

## Запись record

Сначала программируются marker и metadata, затем payload словами. Последнее
неполное слово дополняется erased bytes (0xFF). Commit marker записывается
только после успешной записи всего payload. При успехе возвращается адрес
payload для RAM index.

## Проверка страницы

Заголовок валиден, только если совпадают start и commit markers. Generation
читается после этой проверки. Проверка erased tail читает все слова до конца
страницы и прекращается на первом запрограммированном слове.

## Зависимости

Использует [flash_access](flash_access.md). Вызывается Flash Storage,
[page_loader](page_loader.md) и [page_rotation](page_rotation.md).
