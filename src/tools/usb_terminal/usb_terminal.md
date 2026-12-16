# usb_terminal

## Назначение

`usb_terminal` преобразует USB CDC ACM byte stream в завершённые строки
и предоставляет редактирование текущей строки. Он объединяет control
decoder, EOL detector, line editor и command history.

## API

```c
typedef enum {
    USB_TERMINAL_LINE_OK,
    USB_TERMINAL_LINE_TOO_LONG,
    USB_TERMINAL_LINE_INVALID
} usb_terminal_line_result_t;
typedef void (*usb_terminal_line_handler_t)(
    usb_terminal_line_result_t result, char const *line);

bool usb_terminal_init(
    usb_terminal_line_handler_t line_handler, char const *line_ending);
void usb_terminal_process(void);
bool usb_terminal_write(uint8_t const *data, size_t size);
```

Callback получает строку, действительную только на время вызова. Для
TOO_LONG или INVALID указатель равен NULL. NUL byte не принимается как
содержимое строки.

## Инициализация

`usb_terminal_init()` проверяет callback и line ending, затем инициализирует
EOL detector, control decoder, line editor, command history и USB Port.
Editor output handler направляется в `usb_terminal_write()`; USB Port RX
callback направляется в `receive()`.

## Входной поток

USB Port передаёт RX block в `receive()`. Control decoder отделяет обычные
данные от Backspace/Delete и поддерживаемых CSI key sequences. Обычные bytes
поступают в EOL detector.

EOL detector удерживает возможный prefix line ending между USB packets и
передаёт подтверждённые data bytes редактору. При полном EOL вызывается
`complete_line()`: echo окончания строки, передача результата line callback,
добавление корректной команды в history и reset редактора.

CLI выбирает CR (`\r`) как line ending. Терминал поддерживает
настраиваемую последовательность длиной до четырёх bytes.

## Редактирование

Поддерживаются вставка UTF-8 bytes, Backspace/Delete, Left/Right, Home/End,
Up/Down для истории и перерисовка через CR и ANSI CSI sequences.

Если вывод перерисовки не помещается в TX queue, редактор сохраняет pending
flag и повторяет вывод при следующем `usb_terminal_process()`.

## Длина и invalid input

Line buffer имеет размер 512 bytes с учётом NUL terminator; полезная длина
не превышает 511 bytes. При переполнении строка получает TOO_LONG; дальнейший
ввод echo-ится, но не добавляется в editor buffer. NUL byte переводит строку
в INVALID. Callback получает NULL для обеих ошибок.

## Зависимости

- [usb_port](../../hardware/usb_port/usb_port.md) — CDC ACM transport;
- [control_decoder](internal/control_decoder.md) — control key parsing;
- [eol_detector](internal/eol_detector.md) — EOL recognition;
- [line_editor](internal/line_editor.md) — UTF-8 editing и display;
- [command_history](internal/command_history.md) — последние команды;
- [utf8_support](../common_utils/utf8_support.md) — byte/code point mapping.

USB Terminal не разбирает команды и не знает HSV Picker. Завершённые строки
передаются callback клиента, в данном проекте —
[hsv_picker_cli](../../hsv_picker/cli/hsv_picker_cli.md).
