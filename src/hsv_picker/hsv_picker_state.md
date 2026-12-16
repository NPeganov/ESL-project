# hsv_picker_state

## Назначение

`hsv_picker_state` отвечает только за persistence текущего HSV Picker цвета.
Он не управляет LED и не выбирает момент сохранения по пользовательскому
сценарию — это решение принимает `hsv_picker`.

## API и результаты

```c
picker_state_result_t picker_state_load(color_hsv_t *hsv);
bool picker_state_schedule_save(color_hsv_t const *hsv);
bool picker_state_process(void);
```

Результаты загрузки:
- `PICKER_STATE_SUCCESS` — корректный цвет загружен;
- `PICKER_STATE_NOT_FOUND` — ключ отсутствует;
- `PICKER_STATE_INVALID_ARGUMENT` — NULL output pointer;
- `PICKER_STATE_STORAGE_ERROR` — ошибка storage, неожиданный размер или
  некорректный HSV payload.

## Формат данных

Используется ключ `PICKER_STATE_CURRENT_COLOR_KEY = 1`. Payload имеет
`COLOR_HSV_DATA_SIZE` = 4 байта: Hue low byte, Hue high byte, Saturation,
Value. Encode/decode и диапазоны принадлежат модулю
[color](../tools/common_utils/color.md).

## Загрузка

`picker_state_load()` читает ключ 1 через
[flash_storage_read()](../tools/flash_storage/flash_storage.md). Отсутствие
ключа возвращается отдельно от ошибки. Для успеха размер обязан точно
совпадать с четырьмя байтами; затем payload декодируется и проверяется.

## Отложенная запись

`picker_state_schedule_save()` проверяет pointer и диапазоны HSV до
обновления состояния. Затем в critical region копирует значение в
`m_save_color` и устанавливает `m_save_pending`.

`picker_state_process()` атомарно забирает pending flag и snapshot, очищая
флаг до выхода из critical region. Если запрос отсутствует, возвращает true.
Иначе кодирует snapshot и вызывает `flash_storage_write(key=1)` вне critical
region. При ошибке пишет log и возвращает false; при успехе пишет
`Saved HSV color: ...`.

Если новый запрос появляется после снятия snapshot, он остаётся pending для
следующего вызова. Несколько запросов до обработки объединяются: сохраняется
последний запрошенный HSV.

## Зависимости

Использует Flash Storage, color encode/decode и USB logger. Вызывается
только прикладным модулем [hsv_picker](hsv_picker.md). Инициализация общего
Flash Storage выполняется в `main()` раньше загрузки состояния.
