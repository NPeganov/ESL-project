# page_loader

## Назначение

`page_loader` сканирует выбранную активную страницу и строит RAM index,
содержащий последнюю committed запись каждого ключа.

## API

```c
flash_storage_result_t load_page(storage_state_t *storage);
```

## Алгоритм

Сканирование начинается сразу после 12-byte page header. Для каждой записи
проверяются start marker, key != 0, payload size 1…1024, граница страницы,
commit marker и возможность разместить новый ключ в RAM index.

Если key уже присутствует, index entry обновляется адресом новой версии.
После scan в index остаётся последняя committed версия каждого ключа.

Erased word означает чистый конец только если весь оставшийся хвост страницы
erased. Если в хвосте есть programmed word, это повреждённая или незавершённая
запись. Любая некорректная запись завершает scan; предыдущие записи сохраняются.

## Write offset

При чистом erased tail `write_offset` устанавливается на начало хвоста.
При повреждении, незавершённой записи или нехватке места для record header
write offset устанавливается в PAGE_SIZE: дальнейший append запрещён и
следующая запись должна инициировать page rotation.

## Зависимости

Использует [storage_layout](storage_layout.md), [flash_access](flash_access.md)
и [storage_state](storage_state.md). Вызывается из `flash_storage_init()`.
