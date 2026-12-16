# storage_state

## Назначение

`storage_state` описывает runtime состояние Flash Storage и предоставляет
поиск записи по key. Он не выполняет физический Flash I/O.

## Структуры

`storage_entry_t` содержит key, payload size и физический адрес последнего
committed payload.

`storage_state_t` содержит массив до `FLASH_STORAGE_MAX_KEYS` entries,
число entries, адрес активной страницы, generation, write offset и флаг
initialized. Если write offset равен PAGE_SIZE, append в текущую страницу
отключён.

## API

```c
int state_find_entry(storage_state_t *storage, uint16_t key);
```

Линейно ищет key в диапазоне `entry_count` и возвращает индекс или -1.

## Использование

Единственный экземпляр `storage_state_t` принадлежит `flash_storage.c`.
Loader заполняет его при старте; write path обновляет после commit; rotation
формирует новый index и переключает active page.

## Граница ответственности

Структура и поиск не знают формата payload и не обращаются к NVMC.
