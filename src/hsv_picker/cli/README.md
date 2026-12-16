# cli

- [hsv_picker_cli.md](hsv_picker_cli.md) — приём готовых строк, маршрутизация
  команд и формирование ответов.
- [internal/command_parser.md](internal/command_parser.md) — грамматика,
  разбор аргументов и структура результата.

CLI включается compile-time switch `ESTC_USB_CLI_ENABLED`. Транспорт и
редактор строк находятся в [usb_terminal](../../tools/usb_terminal/README.md).
