# hardware

Аппаратный слой предоставляет сервисы времени, низкоуровневый PWM и USB CDC ACM
transport. Он не содержит пользовательскую логику HSV Picker.

## Модули

- [clock_service](clock_service/clock_service.md) — общий запрос LFCLK.
- [timer_service](timer_service/timer_service.md) — инициализация app_timer
  после готовности LFCLK.
- [pwm](pwm/pwm.md) — низкоуровневый nrfx PWM0 driver.
- [usb_port](usb_port/usb_port.md) — CDC ACM RX/TX transport.

## Зависимости и границы

`clock_service` и `timer_service` используются прикладными и hardware
модулями, которым нужны LFCLK и app_timer. `usb_port` использует clock service
только когда самостоятельно владеет USB stack (без `USB_LOGGER_ENABLED`).

PWM driver не знает назначения выходов; назначение каналов жёлтому и RGB LED
задаётся выше, в [leds_pwm](../tools/leds/leds_pwm.md).
