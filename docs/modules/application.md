# Прикладной уровень

## main

`src/main.c` — точка входа и координатор жизненного цикла. Он не реализует пользовательские сценарии. Порядок запуска:

1. `usb_logger_init()`.
2. `flash_storage_init()` — общее хранилище готовится до его потребителей.
3. При `ESTC_USB_CLI_ENABLED=1` — `cc_init()`.
4. `hsv_picker_init()`.
5. `hsv_picker_start()` — включение обработки кнопки.
6. При включённом CLI — `hsv_picker_cli_init()`.
7. Главный цикл: `hsv_picker_cli_process()` (если включён), `hsv_picker_process()`, `usb_logger_process()`, `__WFE()`.

Ошибка инициализации обязательного модуля приводит к `APP_ERROR_HANDLER(NRF_ERROR_INTERNAL)`.

В Makefile CLI compile-time optional. При `ESTC_USB_CLI_ENABLED=0` из сборки исключаются `hsv_picker_cli`, `command_parser` и `colors_collection`; USB Terminal, USB Port и USB Logger остаются в общей сборке.

## hsv_picker

`hsv_picker` — координатор пользовательского поведения. Он:
- хранит текущий режим `NO_INPUT → HUE → SATURATION → BRIGHTNESS → NO_INPUT`;
- обрабатывает события `btn`;
- задаёт паттерн жёлтого LED;
- запускает/останавливает изменение выбранного HSV-компонента через `leds_control`;
- выбирает стартовый HSV и предоставляет API установки/чтения цвета;
- планирует сохранение текущего HSV.

Публичный интерфейс: `hsv_picker_init()`, `hsv_picker_start()`, `hsv_picker_process()`, `hsv_picker_set_rgb()`, `hsv_picker_set_hsv()`, `hsv_picker_get_hsv()`.

`hsv_picker_init()` требует предварительно инициализированный `flash_storage`. Он инициализирует `timer_service` и `leds_control`, загружает состояние через `picker_state_load()`, а при отсутствии записи формирует начальный цвет из `DEVICE_ID`. Для `DEVICE_ID = "6609"` последние две цифры задают 9% круга Hue, что даёт H=32°, S=100%, V=100%.

`hsv_picker_start()` выключает жёлтый индикатор и вызывает `btn_init()`. Кнопка запускается только после подготовки цветового состояния и LED-индикации.

События:
- `BTN_EVENT_DOUBLE_PRESS` переключает режим.
- `BTN_EVENT_HOLD` запускает изменение выбранного компонента, кроме `NO_INPUT`.
- `BTN_EVENT_RELEASE` останавливает изменение и ставит текущее HSV в очередь сохранения.
- `PRESS` и `SINGLE_PRESS` не меняют цвет.

Прикладные callback кнопки выполняются в interrupt/timer callback context; обработчик должен оставаться коротким. Запись Flash выполняется позже из main loop.

## hsv_picker_state

Этот модуль отвечает за persistent state именно текущего HSV, а не за коллекцию именованных цветов.

- Storage key: `1`.
- Формат: четыре байта, кодируемые/декодируемые функциями `color_hsv_encode()` и `color_hsv_decode()`.
- `picker_state_load()` читает запись и проверяет размер и диапазоны HSV.
- `picker_state_schedule_save()` атомарно заменяет pending snapshot.
- `picker_state_process()` забирает snapshot и вызывает `flash_storage_write()` вне critical section.

Если несколько запросов на сохранение поступили до обработки, сохраняется последний snapshot. Flash write не выполняется в callback кнопки.

## colors_collection

Коллекция независима от текущего выбранного цвета.

- Storage key: `2`.
- Максимум 10 записей.
- Максимальная длина имени — 32 байта UTF-8 (не 32 символа).
- В коллекции хранится нормализованное имя и HSV.
- Записи сериализуются переменной длиной: количество, длина имени, байты имени, четыре байта HSV.
- Порядок элементов — порядок добавления.

Публичный API: `cc_init()`, `cc_add_rgb_color()`, `cc_add_hsv_color()`, `cc_delete_color()`, `cc_find_color()`, `cc_get_color_count()`, `cc_get_color_at()`.

При добавлении/удалении модуль сначала сохраняет новую коллекцию в Flash и только после успеха заменяет RAM-копию. Имена переводятся в нижний регистр для ASCII и поддерживаемых кириллических букв; Unicode normalization не выполняется. Дубликаты определяются по нормализованному UTF-8 имени.

## hsv_picker_cli и command_parser

CLI связывает USB Terminal с прикладными API. Он не управляет USB CDC ACM напрямую и не пишет во Flash самостоятельно.

Команды:
- `help`
- `RGB [r g b]`, `HSV [h s v]` — чтение при отсутствии аргументов или установка цвета при наличии трёх значений
- `add_rgb_color r g b name`
- `add_hsv_color h s v name`
- `add_current_color name`
- `del_color name`
- `apply_color name`
- `list_colors`
- `show_color`

`command_parser_parse()` распознаёт команды без учёта ASCII-регистра, разбирает целочисленные аргументы в `uint16_t`, проверяет количество аргументов и отклоняет лишние токены. Проверка предметных диапазонов RGB/HSV выполняется нижним color API.

`hsv_picker_cli_init()` вызывает `usb_terminal_init(receive_terminal_line, USB_TERMINAL_EOL_CR)`. Завершённая строка поступает в callback. CLI отправляет ответы через `usb_terminal_write()`. Терминальный prompt и редактирование строки не относятся к ответственности CLI.

При отключённом CLI `colors_collection` не включается в сборку. Flash Storage при этом остаётся обязательным для сохранения текущего HSV.
