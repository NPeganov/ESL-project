# colors_collection

## Назначение

`colors_collection` хранит именованные HSV-цвета. Он предоставляет операции
добавления, удаления, поиска и перечисления. Текущий цвет RGB LED модуль не
меняет; применение найденного значения выполняет CLI через `hsv_picker`.

## Публичный API

```c
cc_result_t cc_init(void);

cc_result_t cc_add_rgb_color(
    char const *name, uint16_t red, uint16_t green, uint16_t blue,
    color_parameter_t *invalid_parameter);

cc_result_t cc_add_hsv_color(
    char const *name, uint16_t hue, uint16_t saturation, uint16_t value,
    color_parameter_t *invalid_parameter);

cc_result_t cc_delete_color(char const *name);
cc_result_t cc_find_color(char const *name, color_hsv_t *color);
cc_result_t cc_get_color_count(uint8_t *count);
cc_result_t cc_get_color_at(
    uint8_t index, char *name, uint8_t name_buffer_size, color_hsv_t *color);
```

Ограничения: максимум 10 элементов, длина имени до 32 UTF-8 bytes без NUL.
Результаты перечислены в `cc_result_t`: success, not initialized,
invalid argument/name/color, duplicate, not found, full, invalid index,
buffer too small и storage error.

## Инициализация и RAM state

`cc_init()` требует уже инициализированный Flash Storage. Он загружает
payload ключа 2 во временный массив, проверяет всю коллекцию и только после
успеха копирует её в глобальное RAM state и устанавливает `m_initialized`.

До успешного завершения остальные API возвращают `CC_NOT_INITIALIZED`.
При успешной загрузке выводится число именованных цветов.

## Нормализация имени

Для входного имени вызывается `utf8_to_lowercase()`. Пустые строки,
некорректные UTF-8 sequences и строки, не помещающиеся в 32 байта, отклоняются.
Преобразуются ASCII A-Z, кириллические А-Я и Ё; остальные корректные code
points сохраняются. Unicode normalization не выполняется.

Нормализованное имя используется и для хранения, и для сравнения. Поэтому
дубликаты проверяются без учёта регистра в поддерживаемых диапазонах.

## Добавление и удаление

RGB input сначала валидируется и преобразуется в HSV через `color`.
HSV input проверяется по диапазонам. Затем общий `add_entry()`:
1. нормализует имя;
2. проверяет дубликат и лимит коллекции;
3. формирует отдельную копию массива;
4. сериализует новую коллекцию и записывает ключ 2;
5. только после успешной записи заменяет RAM state.

Удаление действует аналогично: строит уплотнённую копию без выбранной записи,
сохраняет её, затем заменяет RAM state. Порядок оставшихся записей сохраняется.

При ошибке записи активный RAM snapshot не заменяется незаписанным
изменением.

## Формат payload

Payload переменной длины:
- byte 0 — количество элементов;
- для каждого элемента: длина имени (1 byte), байты имени без NUL,
  четырёхбайтовый HSV payload.

При сериализации записываются только занятые байты. Загрузка проверяет count,
границы каждого элемента, отсутствие NUL внутри имени, корректность HSV,
нормализованность и уникальность имён. Нулевой padding после последней записи
допускается.

## Чтение и перечисление

`cc_find_color()` нормализует входное имя и возвращает HSV, не меняя LED.
`cc_get_color_count()` возвращает число записей. `cc_get_color_at()`
копирует имя и HSV по индексу; буфер должен вместить имя вместе с NUL.
Коллекция хранит элементы в порядке добавления.

## Зависимости и вызывающая сторона

Использует [flash_storage](../../tools/flash_storage/flash_storage.md),
[color](../../tools/common_utils/color.md), [utf8_support](../../tools/common_utils/utf8_support.md)
и USB logger. Инициализируется в `main()`; операции вызываются
[hsv_picker_cli](../cli/hsv_picker_cli.md).
