# ESL-project

Прошивка HSV color picker для nRF52840 на плате PCA10059 (nRF52840 Dongle).

## Назначение

Устройство позволяет изменять цвет RGB LED по модели HSV с помощью одной кнопки, сохранять текущий цвет и управлять коллекцией именованных цветов через USB CLI.

## Сборка и прошивка

SDK ожидается в каталоге `../esl-nsdk`. Проект использует GCC toolchain и DFU через USB.

```sh
make clean && make
make dfu
```

CLI включён по умолчанию. Для сборки без CLI:

```sh
make clean && make ESTC_USB_CLI_ENABLED=0
```

## Архитектура и документация

- [Сквозное описание прошивки](src/main.md) — устройство приложения, запуск, события, данные и аппаратные цепочки.
- [Правила и структура документации](docs/README.md).
- [Документация модулей](docs/modules/README.md).
- [C4-модель](docs/architecture/workspace.dsl) — Structurizr DSL.
- [C4-диаграммы и их состав](docs/architecture/README.md).

## Основные каталоги исходников

- `src/hsv_picker/` — прикладная логика HSV Picker, состояние цвета, CLI и коллекция цветов.
- `src/tools/flash_storage/` — общее двухстраничное Flash-хранилище.
- `src/tools/usb_terminal/` — приём, редактирование и обработка строк USB-терминала.
- `src/tools/usb_logger/` — deferred logging через USB CDC ACM.
- `src/tools/btn/` — аппаратный debounce и логические события кнопки.
- `src/tools/leds/` — логический RGB/HSV и LED PWM-слой.
- `src/tools/common_utils/` — преобразования цветов и UTF-8.
- `src/hardware/` — USB CDC ACM transport, PWM, clock и timer services.

## Версия документации

Документация в ветке `documentation` описывает исходники ветки `workshop-8`, коммит `c00df6fe17e196e21083ebf8a452bf09e6a77afc`. При последующем изменении реализации документация должна обновляться относительно нового исходного коммита.
