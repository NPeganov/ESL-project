# hsv_picker_cli

## Назначение

`hsv_picker_cli` связывает USB Terminal с прикладными API HSV Picker и
Colors Collection. Модуль принимает завершённые строки, логирует исходную
команду, вызывает parser, маршрутизирует результат и отправляет текстовый
ответ обратно в терминал.

## API

```c
bool hsv_picker_cli_init(void);
void hsv_picker_cli_process(void);
```

Инициализация вызывает `usb_terminal_init(receive_terminal_line, "\r")`.
CLI использует CR как line ending. `hsv_picker_cli_process()` делегирует
обслуживание USB events и повтор вывода строки в `usb_terminal_process()`.

## Обработка команды

`receive_terminal_line()` принимает результат терминального уровня.
Только `USB_TERMINAL_LINE_OK` с непустым указателем логируется как
`CLI command: ...`. Некорректная, слишком длинная или отсутствующая строка
не передаётся parser и получает общий ответ unknown/invalid.

`process_command_line()` вызывает `command_parser_parse()`, затем
маршрутизирует enum команды:
- help — список команд и диапазоны из общего color API;
- RGB/HSV — чтение текущего цвета или применение новых значений через
  `hsv_picker_set_rgb/hsv`;
- add_rgb_color/add_hsv_color/add_current_color — запись в collection;
- del_color — удаление записи;
- apply_color — поиск записи и применение через `hsv_picker_set_hsv()`;
- list_colors — перечисление записей;
- show_color — вывод HSV и рассчитанного RGB.

Добавление именованного цвета не меняет текущий LED color. `apply_color`
изменяет текущий цвет и через HSV Picker планирует его сохранение.

## Вывод и ошибки

Ответы формируются в локальных буферах через `snprintf()` и отправляются
`usb_terminal_write()`. Проверяется, что форматированная длина положительна
и меньше размера буфера.

Ошибки цветовых параметров отображают имя компонента, переданное значение и
диапазон из `color_get_range()`. Ошибки коллекции отображают duplicate,
not found, full, invalid name, invalid color и storage error.

`usb_terminal_write()` возвращает результат помещения блока в очередь,
а не подтверждение получения host.

## Зависимости

- [command_parser](internal/command_parser.md) — синтаксический разбор;
- [usb_terminal](../../tools/usb_terminal/usb_terminal.md) — ввод/вывод строк;
- [hsv_picker](../hsv_picker.md) — текущий цвет;
- [colors_collection](../colors_collection/colors_collection.md) — именованные
  цвета;
- [color](../../tools/common_utils/color.md) — диапазоны и RGB/HSV conversion;
- [usb_logger](../../tools/usb_logger/usb_logger.md) — запись принятой команды.
