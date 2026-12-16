# Архитектура прошивки HSV Picker

## 1. Назначение устройства

Прошивка работает на nRF52840 (плата PCA10059 / nRF52840 Dongle) и реализует HSV color picker.

Пользователь выбирает режим одной кнопкой и удержанием изменяет один из компонентов HSV. RGB LED отображает выбранный цвет, отдельный жёлтый LED показывает активный режим. Через USB CDC ACM доступны командный интерфейс и диагностическое логирование. Текущий HSV и коллекция именованных цветов сохраняются во внутренней Flash.

Диапазоны:
- Hue: 0…359 градусов;
- Saturation: 0…100%;
- Value: 0…100%;
- RGB: 0…255 на канал.

## 2. Системные границы

Внутри одного firmware image находятся все прикладные модули, tools и hardware abstraction. Они не являются отдельными процессами или контейнерами ОС.

Внешняя сторона:
- оператор управляет устройством кнопкой и вводит команды;
- USB host предоставляет два CDC ACM канала: терминальный канал команд и канал логов;
- Nordic nRF5 SDK предоставляет драйверы и runtime services (USBD/CDC ACM, GPIOTE, app_timer, clock, PWM, NVMC, logger).

Внутренняя Flash nRF52840 — физический ресурс устройства, которым управляет модуль `flash_storage`.

## 3. Архитектурные слои

```text
main
├── usb_logger
├── flash_storage
├── colors_collection       (если ESTC_USB_CLI_ENABLED=1)
├── hsv_picker
│   ├── timer_service
│   │   └── clock_service
│   ├── picker_state
│   │   └── flash_storage
│   ├── btn
│   │   └── btn_hw
│   └── leds_control
│       ├── leds_control_hsv
│       ├── leds_control_yellow
│       └── leds_pwm
│           ├── color
│           └── hardware/pwm
├── hsv_picker_cli          (если ESTC_USB_CLI_ENABLED=1)
│   ├── command_parser
│   ├── usb_terminal
│   │   ├── control_decoder
│   │   ├── eol_detector
│   │   ├── line_editor
│   │   └── command_history
│   └── colors_collection
│       ├── flash_storage
│       ├── color
│       └── utf8_support
└── usb_logger_process
```

Эта схема показывает основные зависимости. Полная модель компонентов и их связи находятся в [C4 workspace](../docs/architecture/workspace.dsl).

## 4. Запуск и основной цикл

Порядок инициализации в `main()`:

1. `usb_logger_init()` настраивает Nordic logger и включённые backends.
2. `flash_storage_init()` выбирает активную страницу и восстанавливает RAM index.
3. При включённом CLI вызывается `cc_init()`, который загружает коллекцию именованных цветов.
4. `hsv_picker_init()` подготавливает LFCLK/app_timer, LED control и текущее HSV состояние.
5. `hsv_picker_start()` выключает жёлтый LED и включает обработку кнопки.
6. При включённом CLI `hsv_picker_cli_init()` инициализирует USB Terminal и регистрирует line callback.
7. Основной цикл обслуживает CLI, отложенное сохранение HSV и deferred logger, затем выполняет `__WFE()`.

```c
while (true) {
#if ESTC_USB_CLI_ENABLED
    hsv_picker_cli_process();
#endif
    hsv_picker_process();
    usb_logger_process();
    __WFE();
}
```

При `ESTC_USB_CLI_ENABLED=0` из сборки исключаются CLI, parser и colors_collection. USB Terminal и USB Port остаются частью сборки, но CLI не инициализирует терминал.

## 5. Пользовательское управление

Двойное нажатие переключает режимы:

```text
NO_INPUT → HUE → SATURATION → BRIGHTNESS → NO_INPUT
```

| Режим | Изменяемый компонент | Жёлтый LED |
|---|---|---|
| NO_INPUT | Нет | OFF |
| HUE | Hue | Медленное плавное мигание |
| SATURATION | Saturation | Быстрое плавное мигание |
| BRIGHTNESS | Value | ON |

`btn_hw` подтверждает физическое состояние после debounce 10 мс. `btn` классифицирует PRESS/RELEASE/SINGLE_PRESS/DOUBLE_PRESS/HOLD: HOLD наступает через 250 мс, окно двойного нажатия — 1000 мс. Первое подтверждённое состояние после старта только синхронизирует состояние и не создаёт пользовательское событие.

При HOLD HSV Picker запускает изменение компонента, соответствующего текущему режиму. RELEASE останавливает изменение. Контроллер сохраняет прогресс и при повторном запуске того же параметра продолжает цикл с паузы.

## 6. LED control и аппаратный PWM

`leds_control` — прикладной фасад. Он запускает один repeated app_timer с периодом 10 мс и передаёт один timestamp двум алгоритмам:
- `leds_control_hsv` изменяет H/S/V;
- `leds_control_yellow` вычисляет яркость жёлтого индикатора.

Оба контроллера обновляют `leds_pwm`. Этот модуль назначает каналы платы: 0 — yellow, 1 — red, 2 — green, 3 — blue. Он хранит кэш RGB/HSV и скрывает active-low полярность.

`hardware/pwm` управляет PWM0 nRF52840: база 1 MHz, выходная частота 1 kHz, TOP=999, четыре канала. Duty 0…255 копируется в playback sequence обработчиком периферии с интервалом 10 мс. PWM продолжает генерироваться независимо от main loop.

## 7. Хранение данных

Общее хранилище `flash_storage` использует две страницы по 4096 байт:
- Page A: `0xDD000`;
- Page B: `0xDE000`.

Записи append-only, переменной длины, с commit marker. RAM index содержит последнюю committed версию каждого ключа. При заполнении активной страницы актуальные значения переносятся на вторую страницу; новая страница становится активной только после записи page commit marker.

| Key | Владелец | Содержимое |
|---:|---|---|
| 1 | `hsv_picker_state` | Текущий HSV, 4 байта |
| 2 | `colors_collection` | Коллекция именованных цветов, переменная длина |

`flash_storage` не знает семантику ключей. Неизвестные ключи сохраняются при page rotation.

Текущий HSV загружается через `picker_state_load()`. Если записи нет, HSV формируется из `DEVICE_ID`. Запросы на сохранение объединяются в один pending snapshot; физическая запись выполняется из `hsv_picker_process()` в главном цикле.

Коллекция содержит максимум 10 именованных цветов. Имя — UTF-8 строка до 32 байт; нормализация ограничена преобразованием ASCII и поддерживаемых кириллических заглавных букв в нижний регистр. Unicode normalization не выполняется.

## 8. USB и CLI

USB Logger и USB Terminal используют отдельные CDC ACM instances. Logger обслуживает диагностические сообщения Nordic logger. Terminal передаёт принятые байты в `control_decoder`, `eol_detector` и `line_editor`; после завершения строки вызывает callback CLI.

CLI использует `command_parser` для синтаксического разбора. Семантические операции делегируются `hsv_picker` и `colors_collection`. Ответы отправляются через `usb_terminal_write()`.

`usb_port_write()` подтверждает помещение всего блока в программную TX queue, а не физическую доставку USB host. Передача асинхронна: очередь 1024 байта, TX chunks до 64 байт.

Поддерживаемые команды:
- `help`;
- `RGB [r g b]`, `HSV [h s v]`;
- `add_rgb_color r g b name`;
- `add_hsv_color h s v name`;
- `add_current_color name`;
- `del_color name`;
- `apply_color name`;
- `list_colors`;
- `show_color`.

## 9. Таймеры и контексты выполнения

| Таймер / service | Владелец | Назначение |
|---|---|---|
| LFCLK request | `clock_service` | Общая низкочастотная clock dependency |
| app_timer framework | `timer_service` | Инициализация framework после LFCLK |
| Repeated timer, 10 мс | `leds_control` | Обновление HSV и yellow controllers |
| Debounce timer, 10 мс | `btn_hw` | Подтверждение физического уровня |
| HOLD timer, 250 мс | `btn` | Классификация удержания |
| Double-press timer, 1000 мс | `btn` | Окно распознавания двойного нажатия |
| PWM sequence callback | `hardware/pwm` | Обновление duty в playback sequence |

Кнопочные callbacks выполняются из GPIOTE/app_timer interrupt context. Deferred logging не выполняет синхронную USB передачу внутри таких callbacks. Flash write для текущего HSV выполняется из main loop; операции коллекции вызываются CLI callback и используют синхронный Flash Storage API.

## 10. Модульная документация и C4

- [Application](../docs/modules/application.md)
- [USB](../docs/modules/usb.md)
- [Input and LEDs](../docs/modules/input-and-leds.md)
- [Flash Storage](../docs/modules/flash-storage.md)
- [C4 diagrams](../docs/architecture/README.md)

Подробные API-контракты сверяются с заголовками в `src/`. C4 отражает модули проекта и зависимости между ними; внутренние функции и детали реализации остаются в Markdown.
