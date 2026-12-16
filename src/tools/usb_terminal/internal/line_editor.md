# line_editor

## Назначение

`line_editor` хранит редактируемую строку, byte position курсора и
перерисовывает её в терминале. Он не обрабатывает USB RX и не классифицирует
escape sequences.

## API

- init/reset: `editor_init()`, `editor_reset()`;
- line access: `editor_get_line()`, `editor_set_line()`;
- editing: `editor_insert_byte()`, `editor_handle_backspace()`,
  `editor_handle_delete()`;
- cursor: `editor_move_left/right/home/end()`;
- display: `editor_refresh_line()`.

Buffer size — 512 bytes включая NUL; максимальная длина — 511 bytes.

## UTF-8 model

Курсор хранится как byte offset. Вставка принимает по одному байту, поэтому
один UTF-8 символ может потребовать нескольких вызовов. Backspace и Delete
удаляют целый code point через `utf8_get_previous_char_size()` и
`utf8_get_next_char_size()`. Left/Right перемещают курсор на один code point.
Home/End используют `utf8_count_characters()` для вычисления количества
cursor steps.

Редактор предполагает корректный UTF-8 в местах, где выполняются code point
operations.

## Перерисовка

Полное обновление: carriage return, вывод текущей строки, ANSI CSI erase-line,
затем перемещение курсора назад от конца к логической позиции.

Если output handler не принимает полный блок, `m_line_refresh_pending`
остаётся true. Следующий вызов refresh повторяет вывод. Простое движение
курсора не отправляется, пока требуется полная перерисовка.

## Зависимости

Использует [utf8_support](../../common_utils/utf8_support.md) и ANSI
constants [terminal_escape](terminal_escape.md). Output handler передаётся
[usb_terminal](../usb_terminal.md).
