# usb_terminal/internal

- [control_decoder.md](control_decoder.md) — ESC/CSI state machine и key events.
- [eol_detector.md](eol_detector.md) — поиск заданной последовательности EOL.
- [line_editor.md](line_editor.md) — буфер, UTF-8 cursor и перерисовка.
- [command_history.md](command_history.md) — кольцевая история из 10 команд.
- [terminal_escape.md](terminal_escape.md) — ANSI/ASCII control constants.

Это внутренние модули USB Terminal, не предназначенные для прямого вызова
прикладным кодом.
