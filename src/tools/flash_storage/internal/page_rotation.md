# page_rotation

## Назначение

`page_rotation` выполняет compaction: переносит последние версии всех
ключей на неактивную страницу и добавляет новое значение.

## API

```c
uint32_t page_compacted_size(
    storage_state_t *storage, uint16_t data_size, int replaced_entry_index);
flash_storage_result_t page_rotate(
    storage_state_t *storage, uint16_t key, const void *data,
    uint16_t data_size, int replaced_entry_index);
```

## Последовательность rotation

1. Вычисляется размер compacted page с учётом замены старого значения ключа
   или добавления нового.
2. Выбирается страница, не являющаяся active.
3. Проверяется capacity до erase.
4. Неактивная страница стирается.
5. Записывается page start marker и следующий generation, пока без commit.
6. Все актуальные записи, кроме заменяемого ключа, копируются на новую страницу.
7. Добавляется новое значение.
8. Записывается page commit marker.
9. Только после commit обновляется RAM index и active-page state.

Если этап до commit завершился ошибкой, RAM state продолжает ссылаться на
прежнюю активную страницу. При следующем старте незакоммиченная новая страница
не будет выбрана.

## Неизвестные ключи

Rotation копирует все записи RAM index, кроме заменяемого key. Модуль не
фильтрует ключи по владельцу или назначению; неизвестные ключи сохраняются.

## Зависимости

Использует [storage_layout](storage_layout.md), [flash_access](flash_access.md)
и [storage_state](storage_state.md). Вызывается из `flash_storage_write()`,
когда append невозможен или неудачен.
