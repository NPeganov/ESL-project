# hsv_picker

Каталог содержит прикладную подсистему HSV Picker и необязательные компоненты
CLI и коллекции именованных цветов.

## Основные модули

- [hsv_picker.md](hsv_picker.md) — режимы, события кнопки, стартовый цвет и
  публичный API управления текущим цветом.
- [hsv_picker_state.md](hsv_picker_state.md) — загрузка и отложенное сохранение
  текущего HSV в Flash.
- [colors_collection/](colors_collection/README.md) — именованные цвета.
- [cli/](cli/README.md) — USB CLI и синтаксический parser.
- [leds_control/](leds_control/README.md) — алгоритмы изменения HSV и
  индикации жёлтого LED.

## Сквозная логика

`hsv_picker` получает события от `tools/btn`, выбирает режим и передаёт
команды в `leds_control`. Текущий цвет читается и изменяется через этот
прикладной API. Состояние цвета сохраняет `hsv_picker_state`, используя
общее `tools/flash_storage`.

CLI является compile-time optional через `ESTC_USB_CLI_ENABLED`. Он использует
`colors_collection` для именованных значений, но не владеет текущим цветом:
для чтения и применения цвета обращается к `hsv_picker`.
