# leds_control

- [leds_control.md](leds_control.md) — фасад, общий timer и routing вызовов.
- [leds_control_hsv.md](leds_control_hsv.md) — изменение выбранного HSV
  компонента по elapsed time.
- [leds_control_yellow.md](leds_control_yellow.md) — паттерны яркости жёлтого LED.

Подсистема не владеет app_timer framework: он должен быть подготовлен
[timer_service](../../hardware/timer_service/timer_service.md).
