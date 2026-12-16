# terminal_escape

## Назначение

`terminal_escape.h` содержит compile-time constants для ANSI CSI и
ASCII control characters. Отдельного runtime module и состояния у него нет.

## Константы

Определяет ESC, CSI start, cursor forward/backward/up/down/home/end,
erase-line, Insert/Delete parameters и final byte, максимальное значение
CSI parameter, диапазон final bytes, Backspace и DEL.

## Использование

Константы используют [control_decoder](control_decoder.md) для распознавания
входных key sequences и [line_editor](line_editor.md) для формирования
выходных cursor/erase sequences. Заголовок не зависит от SDK.
