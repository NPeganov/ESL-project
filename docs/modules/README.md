# Документация модулей

Подробные описания сгруппированы по архитектурной ответственности, а не по каждому исходному файлу.

| Документ | Состав |
|---|---|
| [Application](application.md) | `main`, `hsv_picker`, `hsv_picker_state`, CLI, parser, colors_collection |
| [USB](usb.md) | `usb_terminal`, редактор строки, декодер клавиш, EOL detector, history, `usb_port`, `usb_logger` |
| [Input and LEDs](input-and-leds.md) | `btn`, `btn_hw`, `leds_control`, HSV/yellow controllers, `leds_pwm`, PWM, color и UTF-8 utilities, timer/clock services |
| [Flash Storage](flash-storage.md) | публичное хранилище, индекс RAM, layout записей, загрузка страницы, ротация и доступ к NVMC |

## Уровни ответственности

- Прикладные модули определяют поведение устройства и семантику данных.
- Общие tools предоставляют повторно используемые функции и не должны зависеть от HSV Picker.
- Hardware modules скрывают периферию nRF52840 за узкими интерфейсами.
- Nordic SDK предоставляет нижележащие драйверы и инфраструктуру; он не входит в исходники проекта.
