# command_parser

## Назначение

`command_parser` разбирает полную NUL-terminated строку терминала в
`command_parser_data_t`. Он знает грамматику команд и типы аргументов,
но не выполняет операции и не отправляет ответы.

## API и результат

```c
bool command_parser_parse(
    char const *line, command_parser_data_t *command_data);
```

Структура результата содержит enum команды, три uint16 parameters, флаг
`show_current` и имя размером `CC_MAX_NAME_LENGTH + 1`.

## Грамматика

Команды распознаются без учёта ASCII регистра:
- `HELP`;
- `RGB [red green blue]`;
- `HSV [hue saturation value]`;
- `ADD_RGB_COLOR r g b name`;
- `ADD_HSV_COLOR h s v name`;
- `ADD_CURRENT_COLOR name`;
- `DEL_COLOR name`;
- `APPLY_COLOR name`;
- `LIST_COLORS`;
- `SHOW_COLOR`.

Для RGB и HSV отсутствие аргументов означает запрос текущего значения.
Если аргументы присутствуют, обязательны все три числа. Для остальных команд
число аргументов фиксировано.

## Лексический разбор

`next_token()` разделяет токены по пробелам и tab. Числовые аргументы
принимают только десятичные ASCII digits; знак, префикс и разделитель
не допускаются. Переполнение uint16 обнаруживается до арифметического шага.

Name — один токен UTF-8, ограниченный 32 байтами. Parser проверяет длину,
но UTF-8 validity и нормализацию делегирует `colors_collection`.

После разбора всех обязательных аргументов parser проверяет отсутствие
лишнего токена. Любая синтаксическая ошибка возвращает false.

## Внутренние функции

- `token_equals()` сравнивает имя команды с ASCII case folding через
  `toupper()`;
- `parse_uint_value()` проверяет цифры и overflow uint16;
- `parse_name_token()` копирует имя и добавляет NUL;
- `next_token()` перемещает cursor по входной строке.

## Зависимости

Header включает типы коллекции для определения максимального размера имени.
Вызывается только [hsv_picker_cli](../hsv_picker_cli.md). Не зависит от USB,
logger или Flash.
