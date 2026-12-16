# USB и терминальный интерфейс

## Общая схема

Прошивка использует USB CDC ACM для двух независимых потоков:
- USB Logger — диагностические сообщения Nordic logger;
- USB Terminal — команды и ответы CLI.

При включённом `USB_LOGGER_ENABLED` USB stack и CDC ACM logger backend управляются Nordic USB logging backend. `usb_port` добавляет собственный CDC ACM class instance, но не запускает event processing самостоятельно. В standalone-конфигурации без USB Logger `usb_port` инициализирует USB stack и clock service сам.

## usb_logger

Файлы: `src/tools/usb_logger/usb_logger.c/.h`.

Публичный интерфейс:
- `usb_logger_init()` — `NRF_LOG_INIT(NULL)` и `NRF_LOG_DEFAULT_BACKENDS_INIT()`;
- `usb_logger_process()` — `LOG_BACKEND_USB_PROCESS()`, затем `NRF_LOG_PROCESS()`;
- `log_info()`, `log_warn()`, `log_error()` — application macros поверх Nordic logger;
- `log_string()` — копирование временной строки в deferred log buffer через `NRF_LOG_PUSH()`.

В `app_config.h` включён deferred logging. Реальная обработка backend выполняется регулярно из главного цикла. USB backend может отбросить сообщения, пока соответствующий CDC ACM порт закрыт. Logger не владеет прикладными таймерами.

## usb_port

Файлы: `src/hardware/usb_port/usb_port.c/.h`.

API:
- `usb_port_init(rx_handler)`;
- `usb_port_process()`;
- `usb_port_write(data, size)`.

RX callback получает указатель на временный буфер, действительный только во время callback. TX API возвращает `true`, если весь блок скопирован в программную очередь, а не если он уже физически передан хосту.

Очередь TX — 1024 байта; передача идёт блоками до 64 байт через отдельный буфер. Следующий блок отправляется по событию `TX_DONE`. При закрытии порта очередь очищается. Данные не должны трактоваться как гарантированно доставленные только на основании успешного `usb_port_write()`.

## usb_terminal

Файлы: `src/tools/usb_terminal/`.

API:
- `usb_terminal_init(line_handler, line_ending)`;
- `usb_terminal_process()`;
- `usb_terminal_write(data, size)`.

Terminal принимает сырые RX-байты через `usb_port`, декодирует управляющие клавиши, распознаёт настроенный EOL, редактирует строку и вызывает line handler после завершения ввода. В CLI используется CR как входной line ending. Вывод завершённой строки использует CRLF.

Line handler получает результат `OK`, `TOO_LONG` или `INVALID`. Указатель на строку действителен только в течение callback. NUL не принимается как содержимое команды. История содержит только команды, не ответы терминала.

### Внутренние компоненты

- `control_decoder` — превращает обычные данные и escape sequences в события DATA, BACKSPACE, DELETE, LEFT/RIGHT, UP/DOWN, HOME/END. Состояние escape sequence сохраняется между RX-блоками.
- `eol_detector` — отделяет заданную последовательность конца строки от данных; незавершённый префикс EOL удерживается между вызовами.
- `line_editor` — хранит строку, курсор и состояние перерисовки; реализует вставку байтов, удаление UTF-8 code point и перемещение курсора.
- `command_history` — хранит до 10 команд и поддерживает навигацию вверх/вниз.
- `terminal_escape` — константы ANSI/VT escape sequences, используемые редактором.

Редактор и история не знают грамматику CLI. Терминал не знает смысл RGB/HSV-команд.

## Поток команды

1. Host передаёт байты в CDC ACM RX.
2. `usb_port` передаёт блок в callback `usb_terminal`.
3. `control_decoder` выделяет текстовые байты и управляющие клавиши.
4. Для текстовых байтов `eol_detector` отделяет EOL; остальные байты передаются редактору.
5. При завершении строки `usb_terminal` вызывает CLI callback.
6. CLI разбирает команду, вызывает HSV Picker или Colors Collection и отправляет ответ через `usb_terminal_write()`.
7. `usb_port` помещает ответ в TX queue и отправляет его асинхронно.
