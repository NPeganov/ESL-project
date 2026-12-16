# utf8_support

## Назначение

`utf8_support` предоставляет UTF-8 helpers для имён цветов и редактора
терминальной строки. Модуль не реализует Unicode normalization или полную
таблицу Unicode case folding.

## API

```c
bool utf8_sequence_is_valid(
    uint8_t const *text, size_t remaining, size_t *sequence_length);
bool utf8_to_lowercase(
    char const *input, char *output, size_t output_size);
uint8_t utf8_get_previous_char_size(
    char const *text, size_t cursor_position);
uint8_t utf8_get_next_char_size(char const *text);
size_t utf8_count_characters(
    char const *text, size_t start, size_t end);
```

## Проверка UTF-8

`utf8_sequence_is_valid()` распознаёт последовательности длиной 1–4 байта.
Отклоняются недопустимые lead bytes, недостаточная длина, overlong encodings,
UTF-16 surrogate range и code points выше U+10FFFF.

## Lowercase для имён

`utf8_to_lowercase()` требует непустую NUL-terminated строку. Преобразует
ASCII A-Z, кириллические U+0410…U+042F и Ё U+0401. Остальные корректные code
points сохраняются. Unicode normalization не выполняется.

Преобразование сохраняет длину UTF-8 sequence и отклоняет результат, если
выходной буфер не вмещает символы и завершающий NUL.

## Cursor helpers

Previous/next helpers возвращают длину UTF-8 code point в байтах.
`utf8_count_characters()` считает code points в диапазоне байтовых offset.
Вызывающая сторона обязана передавать границы полных UTF-8 символов.
Функции используются line editor для backspace, delete, cursor movement и
расчёта визуальной позиции.

## Зависимости

Используется [colors_collection](../../hsv_picker/colors_collection/colors_collection.md)
для нормализации имён и [line_editor](../usb_terminal/internal/line_editor.md)
для операций редактирования.
