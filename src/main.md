# main — сквозное описание прошивки

## Назначение

`main.c` — точка входа и верхнеуровневый координатор. Он задаёт порядок
инициализации общих сервисов и прикладных модулей, затем последовательно
обслуживает CLI (если он включён), отложенное сохранение HSV и deferred logger.

Этот документ описывает систему целиком: от запуска и внешних событий до
низкоуровневого управления GPIO/PWM, USB и внутренней Flash. Детали API и
алгоритмов каждого модуля вынесены в Markdown-файлы рядом с исходниками.

## Устройство и функции

Прошивка работает на nRF52840, плата PCA10059 (nRF52840 Dongle). Используются
четыре светодиодных канала: отдельный жёлтый индикатор режима и RGB LED.

Одна кнопка переключает режим выбора параметра и при удержании изменяет
Hue, Saturation или Value. USB CDC ACM предоставляет терминальный интерфейс
команд и отдельный канал диагностического логирования. При включённом CLI
оператор может задавать текущий цвет и управлять именованной коллекцией.

Диапазоны параметров:
- Hue: 0…359 градусов;
- Saturation и Value: 0…100%;
- RGB-каналы: 0…255.

## Дерево ответственности

```text
main
├── usb_logger
│   └── Nordic logger / USB logging backend
├── flash_storage
│   ├── flash_access
│   ├── storage_layout
│   ├── page_loader
│   ├── page_rotation
│   └── storage_state
├── colors_collection                 [ESTC_USB_CLI_ENABLED]
│   ├── color
│   └── utf8_support
├── hsv_picker
│   ├── timer_service
│   │   └── clock_service
│   ├── hsv_picker_state
│   │   └── flash_storage
│   ├── btn
│   │   └── btn_hw
│   └── leds_control
│       ├── leds_control_hsv
│       ├── leds_control_yellow
│       └── leds_pwm
│           ├── color
│           └── hardware/pwm
├── hsv_picker_cli                    [ESTC_USB_CLI_ENABLED]
│   ├── command_parser
│   ├── usb_terminal
│   │   ├── control_decoder
│   │   ├── eol_detector
│   │   ├── line_editor
│   │   ├── command_history
│   │   └── terminal_escape
│   ├── hsv_picker
│   └── colors_collection
└── usb_logger_process
```

Схема отражает направление использования интерфейсов, а не полный список
внутренних вызовов. Модули `tools/` и `hardware/` не являются независимыми
процессами: они входят в один firmware image.

## Запуск: точный порядок инициализации

Точка входа выполняет следующие действия:

1. `usb_logger_init()` инициализирует Nordic logger и включённые backends.
2. `flash_storage_init()` выбирает действующую страницу Flash и строит RAM
   index последних committed значений.
3. При `ESTC_USB_CLI_ENABLED=1` вызывается `cc_init()`: коллекция цветов
   загружается из ключа 2 общего хранилища.
4. `hsv_picker_init()` подготавливает LFCLK/app_timer, инициализирует LED
   control, загружает текущий HSV из ключа 1 или формирует начальный цвет.
5. `hsv_picker_start()` выключает жёлтый индикатор и запускает обработку кнопки.
6. При включённом CLI `hsv_picker_cli_init()` инициализирует USB Terminal и
   регистрирует callback завершённой строки.
7. Основной цикл обслуживает доступные задачи и переводит CPU в ожидание.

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

Порядок важен. Flash Storage должен быть готов до `cc_init()` и
`hsv_picker_init()`. Timer Service подготавливается до создания таймеров
кнопки и LED control. HSV Picker должен быть готов до приёма CLI-команд,
поскольку команды RGB/HSV обращаются к его API.

Если любая обязательная инициализация возвращает ошибку, приложение вызывает
`APP_ERROR_HANDLER(NRF_ERROR_INTERNAL)`; штатный цикл не продолжается.

### Сборка без CLI

При `ESTC_USB_CLI_ENABLED=0` из прикладного сценария исключаются
`colors_collection`, `hsv_picker_cli` и parser. Вызовы их инициализации и
обработки в `main.c` также исключаются препроцессором. Кнопочное управление,
восстановление текущего HSV, LED control, Flash Storage и USB logger остаются.

## Потоки выполнения и контексты

Основной цикл не опрашивает кнопку и не пересчитывает яркость. Он выполняет
три обслуживающих вызова:
- `hsv_picker_cli_process()` обрабатывает события USB Terminal;
- `hsv_picker_process()` выполняет отложенную запись текущего HSV;
- `usb_logger_process()` обрабатывает USB logger backend и очередь deferred
  сообщений.

GPIOTE и app_timer callbacks обрабатывают физические события и временные
алгоритмы. Эти callback-контексты должны оставаться короткими. Flash write
текущего HSV специально вынесен из callback в главный цикл.

CLI callback вызывается при завершении строки в ходе обработки USB-событий.
Операции именованной коллекции используют синхронный API Flash Storage;
поэтому команды изменения коллекции выполняют запись в контексте обработки
терминального события, а не в отдельной фоновой задаче.

## Кнопка: от GPIO до режима HSV Picker

Путь события:

```text
BUTTON_1 GPIO
    |
    v
GPIOTE edge callback
    |
    v
btn_hw: debounce candidate + 10 ms one-shot timer
    |
    v
confirmed pressed/released state
    |
    v
btn: PRESS / RELEASE / SINGLE_PRESS / DOUBLE_PRESS / HOLD
    |
    v
hsv_picker: button_event_handler()
    |
    +--> HOLD          -> lc_start_hsv_change(H/S/V)
    +--> RELEASE       -> lc_stop_hsv_change()
    |                    -> queue current HSV save
    +--> DOUBLE_PRESS  -> advance_mode()
                           -> yellow indication pattern
```

`btn_hw` отвечает за GPIO/GPIOTE и подтверждение стабильного уровня после
10 мс debounce. Первое подтверждённое состояние после старта только
синхронизирует состояние и не создаёт пользовательское событие.

`btn` классифицирует подтверждённые переходы:
- PRESS — подтверждённое нажатие;
- RELEASE — подтверждённое отпускание;
- SINGLE_PRESS — завершённый короткий цикл;
- DOUBLE_PRESS — второй короткий цикл в окне 1000 мс;
- HOLD — непрерывное нажатие длительностью 250 мс.

Для второго короткого цикла приложение получает RELEASE, SINGLE_PRESS и
дополнительный DOUBLE_PRESS. HOLD отменяет ожидающее окно двойного нажатия;
последующий RELEASE не создаёт SINGLE_PRESS.

### Режимы приложения

```text
NO_INPUT -> HUE -> SATURATION -> BRIGHTNESS -> NO_INPUT
```

| Режим | Изменяемый параметр | Жёлтый LED |
|---|---|---|
| NO_INPUT | Нет | OFF |
| HUE | Hue | Медленное плавное мигание |
| SATURATION | Saturation | Быстрое плавное мигание |
| BRIGHTNESS | Value | ON |

Двойное нажатие переключает режим. HOLD запускает изменение компонента,
выбранного режимом; RELEASE останавливает его. Короткое нажатие не меняет цвет.

## HSV: от прикладного решения до физического выхода

`hsv_picker` не управляет PWM напрямую. Он вызывает фасад `leds_control`,
который делегирует работу двум алгоритмам и одному общему таймеру.

```text
hsv_picker
    |
    v
leds_control
    |
    +-- repeated app_timer, 10 ms
           |
           +--> leds_control_hsv
           |       |
           |       +--> leds_pwm_set_hsv()
           |
           +--> leds_control_yellow
                   |
                   +--> leds_pwm_set_yellow_brightness()

leds_pwm
    |
    +--> color: HSV <-> RGB / percent scaling
    |
    +--> hardware/pwm
             |
             +--> nrfx PWM0 -> PCA10059 LED pins
```

`leds_control` запускает один repeated app_timer с периодом 10 мс. Каждый
callback получает один timestamp и передаёт его обоим контроллерам. Это даёт
общую временную точку для расчёта HSV и жёлтой индикации.

### Изменение H/S/V

- Hue совершает полный оборот за 10 секунд.
- Saturation и Value используют треугольную волну с полупериодом 5 секунд.
- В расчёте учитывается суммарное активное время; пауза между отпусканием и
  повторным удержанием не входит в прогресс.
- Повторный запуск того же компонента продолжает сохранённую фазу.
- При выборе другого компонента старый интервал сначала доводится до текущего
  времени, после чего новый цикл начинается от текущего значения нового
  компонента.

Алгоритм основан на исходном значении и elapsed ticks, а не на последовательном
изменении предыдущего результата. Это ограничивает накопление временного дрейфа.

### Жёлтая индикация

Slow pattern: fade-in 1000 мс, hold-on 200 мс, fade-out 1000 мс, hold-off
200 мс. Fast pattern: 150/50/150/50 мс. Переходы яркости линейные. Фаза
рассчитывается по времени от старта паттерна modulo длины цикла.

### Аппаратный PWM

`leds_pwm` связывает каналы PWM с платой: канал 0 — жёлтый, каналы 1–3 —
красный, зелёный и синий. Он скрывает active-low полярность платы и хранит
согласованный RGB/HSV cache.

`hardware/pwm` использует PWM instance 0, базовую частоту 1 МГц, выходную
частоту 1 кГц и TOP=999. Duty задаётся в диапазоне 0…255. Периферия
генерирует сигнал независимо от main loop; обработчик playback sequence
обновляет compare values с интервалом 10 мс.

## Текущий цвет и энергонезависимая память

Общее хранилище `flash_storage` обслуживает несколько независимых ключей.
Оно не интерпретирует содержимое payload.

| Key | Владелец | Payload |
|---:|---|---|
| 1 | `hsv_picker_state` | Текущий HSV, 4 байта |
| 2 | `colors_collection` | Коллекция именованных цветов, переменная длина |

Текущий HSV кодируется как H low byte, H high byte, S, V. При запуске
`hsv_picker_state` читает ключ 1 и проверяет размер и диапазоны. Если ключа
нет, `hsv_picker` формирует default: последние две цифры `DEVICE_ID="6609"`
дают 9%, затем `9 * 360 / 100 = 32°`; S=100, V=100. Это значение ставится
в очередь сохранения.

Запрос на сохранение текущего HSV помещается в pending snapshot. Критическая
секция защищает копирование структуры и флага; само кодирование и
`flash_storage_write()` выполняются позже из `hsv_picker_process()`.

Изменение цвета кнопкой ставит сохранение в очередь при RELEASE. Команды
`RGB`, `HSV` и `apply_color` также ставят новое текущее значение в очередь
через публичный API HSV Picker.

## Flash Storage: физическая организация

Используются две страницы по 4096 байт:
- Page A: `0xDD000`;
- Page B: `0xDE000`.

Заголовок страницы занимает 12 байт: marker, generation, commit marker.
Записи имеют переменную длину и выравниваются на 32-битное слово. Запись
содержит marker, metadata (size и key), payload и commit marker. Commit marker
записывается последним.

При старте выбирается страница с валидными маркерами и более новым generation.
Затем сканируются committed records, а RAM index указывает на последнюю
запись каждого ключа. Если ни одна страница не имеет валидного заголовка,
создаётся начальная страница A.

Когда места недостаточно, актуальные значения переносятся на другую страницу,
после чего туда добавляется новое значение. Новая страница становится активной
только после записи её page commit marker. Неизвестные ключи сохраняются:
Flash Storage не знает, какие прикладные модули владеют ими.

Если при сканировании встречается повреждённая или незавершённая запись,
сканирование останавливается на ней; предыдущие committed значения остаются
доступны, а хвост страницы больше не используется для append.

## USB и командный интерфейс

USB Logger и USB Terminal используют разные CDC ACM instances. USB Logger
принадлежит Nordic logger backend. USB Terminal использует `usb_port` для
приёма и асинхронной передачи байтов.

В конфигурации с `USB_LOGGER_ENABLED` USB Port добавляет свой CDC ACM class
к уже существующему USB stack и использует выделенные интерфейсы/endpoints
после logger. Без этого define USB Port сам инициализирует USB stack и
обслуживает его события.

USB Port имеет RX/TX buffers по 64 байта и TX queue 1024 байта. Успех
`usb_port_write()` означает, что весь блок помещён в программную очередь,
но не означает, что host уже получил данные. При закрытии порта ожидающая
TX-очередь сбрасывается.

USB Terminal преобразует поток байтов в события клавиатуры, выделяет
настроенный EOL, редактирует строку с UTF-8 cursor operations и хранит
последние 10 команд. CLI использует CR (`\r`) как line ending.

Команды:
- `help`;
- `RGB [r g b]`, `HSV [h s v]`;
- `add_rgb_color r g b name`;
- `add_hsv_color h s v name`;
- `add_current_color name`;
- `del_color name`;
- `apply_color name`;
- `list_colors`;
- `show_color`.

Парсер отделяет синтаксис от семантики. Он проверяет число аргументов,
десятичные значения uint16 и длину name token. Проверка допустимых цветовых
диапазонов и UTF-8 нормализация выполняются профильными модулями.

### Коллекция именованных цветов

Коллекция содержит максимум 10 элементов. Максимальная длина имени — 32 байта
UTF-8, не включая завершающий NUL. Для поиска и уникальности имя приводится
к нижнему регистру для ASCII и поддерживаемых кириллических заглавных букв.
Unicode normalization не выполняется; остальные корректные code points
сохраняются без изменений.

Добавление и удаление сначала формируют новый вариант коллекции и записывают
его в Flash, затем заменяют RAM-состояние. Поэтому ошибка записи не должна
применить незаписанное изменение к активной RAM-копии. Коллекция не меняет
текущий цвет при добавлении или поиске; `apply_color` делает это через
HSV Picker.

## Владение общими ресурсами

| Ресурс | Владелец / подготовка | Использование |
|---|---|---|
| LFCLK | `clock_service` | app_timer и USB stack в standalone USB режиме |
| app_timer framework | `timer_service` | Таймеры кнопки и LED control |
| Debounce timer, 10 мс | `btn_hw` | Подтверждение GPIO уровня |
| HOLD timer, 250 мс | `btn` | Классификация удержания |
| Double-press timer, 1000 мс | `btn` | Окно второго короткого нажатия |
| Repeated timer, 10 мс | `leds_control` | HSV и yellow controllers |
| PWM0 | `hardware/pwm` | Аппаратная генерация четырёх LED каналов |
| Flash pages | `flash_storage` | Append, scan и page rotation |
| USB CDC logger | Nordic logger backend | Диагностические сообщения |
| USB CDC terminal | `usb_port` | CLI transport, если CLI включён |

`clock_service` владеет запросом LFCLK и ожидает готовности источника.
`timer_service` инициализирует app_timer после подготовки LFCLK. Клиенты
создают свои таймеры, но не должны повторно инициализировать framework.

## Документация модулей

- [hsv_picker](hsv_picker/hsv_picker.md)
- [hsv_picker_state](hsv_picker/hsv_picker_state.md)
- [colors_collection](hsv_picker/colors_collection/colors_collection.md)
- [hsv_picker_cli](hsv_picker/cli/hsv_picker_cli.md)
- [command_parser](hsv_picker/cli/internal/command_parser.md)
- [leds_control](hsv_picker/leds_control/leds_control.md)
- [leds_control_hsv](hsv_picker/leds_control/leds_control_hsv.md)
- [leds_control_yellow](hsv_picker/leds_control/leds_control_yellow.md)
- [Flash Storage](tools/flash_storage/flash_storage.md)
- [USB Terminal](tools/usb_terminal/usb_terminal.md)
- [USB Port](hardware/usb_port/usb_port.md)
