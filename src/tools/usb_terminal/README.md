# usb_terminal

- [usb_terminal.md](usb_terminal.md) — публичный API строкового терминала и
  orchestration внутренних модулей.
- [internal/](internal/README.md) — decoder, EOL detector, line editor,
  command history и ANSI escape constants.

Транспорт байтов реализует [usb_port](../../hardware/usb_port/usb_port.md).
USB Terminal не знает грамматику CLI-команд.
