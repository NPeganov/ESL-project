# flash_storage

## Назначение

`flash_storage` — общее хранилище payload по 16-bit keys на внутренней Flash
nRF52840. Использует две страницы, append-only записи переменной длины и
RAM index последних committed значений.

Модуль не знает семантику ключей. Payload и его формат принадлежат владельцам.

## Публичный API

```c
flash_storage_result_t flash_storage_init(void);
flash_storage_result_t flash_storage_read(
    uint16_t key, void *data, uint16_t buffer_size, uint16_t *data_size);
flash_storage_result_t flash_storage_write(
    uint16_t key, const void *data, uint16_t data_size);
```

Ограничения: максимум 12 различных ключей в RAM index, максимум 1024 байта
в одном payload, key 0 зарезервирован, размер записи больше нуля.

## Инициализация

`flash_storage_init()` проверяет заголовки обеих страниц. Если обе валидны,
выбирается страница с более новым generation (с учётом signed difference).
Если валидна одна — выбирается она. Если обе невалидны, Page A стирается и
создаётся начальная committed page с generation 0.

Затем `load_page()` сканирует записи и восстанавливает RAM index. Только
после успешной загрузки storage API помечается initialized.

## Read

`flash_storage_read()` проверяет initialized state, key и указатели.
При отсутствии ключа возвращает NOT_FOUND. `data_size` получает сохранённый
размер. Если output buffer меньше payload, возвращается BUFFER_TOO_SMALL и
данные не копируются. Иначе копируется последняя committed версия.

## Write и append

`flash_storage_write()` проверяет ключ, pointer, размер и доступность слота
в RAM index. Перед записью вычисляет размер compacted image, чтобы убедиться,
что актуальные значения помещаются на страницу.

Если в активной странице достаточно места, новая запись добавляется в конец.
RAM index обновляется только после commit marker. Если append не удался,
остаток текущей страницы больше не используется и запускается rotation.

Если места недостаточно, `page_rotate()` переносит актуальные значения
остальных ключей на другую страницу, затем добавляет новую версию ключа.
Старая страница остаётся валидной до commit новой.

## Record integrity и восстановление

Page header и record имеют отдельные start/commit markers. Commit marker
записывается последним. При загрузке незавершённая, повреждённая или
структурно некорректная запись завершает scan. Предыдущие записи остаются
доступны, write offset устанавливается в конец страницы.

Чистый конец страницы распознаётся только если весь хвост от erased word
до конца страницы действительно erased.

## Ключи приложения

| Key | Владелец | Payload |
|---:|---|---|
| 1 | `hsv_picker_state` | 4-byte HSV |
| 2 | `colors_collection` | Variable-length collection |

Другие неизвестные ключи не удаляются при page rotation.

## Внутренние модули

- [flash_access](internal/flash_access.md) — NVMC word read/write/erase.
- [storage_layout](internal/storage_layout.md) — markers, alignment, record IO.
- [page_loader](internal/page_loader.md) — восстановление RAM index.
- [page_rotation](internal/page_rotation.md) — compaction и переключение страниц.
- [storage_state](internal/storage_state.md) — RAM index и active-page state.
