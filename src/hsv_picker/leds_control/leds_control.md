# leds_control

## Назначение

`leds_control` — прикладной фасад управления LED. Он объединяет
board-specific `leds_pwm`, HSV change controller и yellow indicator
controller, а также предоставляет один общий периодический timer.

## API

```c
bool lc_init(void);
color_parameter_t lc_set_rgb(uint16_t r, uint16_t g, uint16_t b);
color_parameter_t lc_set_hsv(uint16_t h, uint16_t s, uint16_t v);
void lc_get_hsv(uint16_t *h, uint8_t *s, uint8_t *v);
void lc_start_hsv_change(lc_change_parameter_t parameter);
void lc_stop_hsv_change(void);
bool lc_set_yellow_pattern(lc_yellow_pattern_t pattern);
```

## Инициализация

`lc_init()` выполняется один раз. Он инициализирует `leds_pwm`, задаёт
yellow brightness 0, сбрасывает оба контроллера, создаёт repeated app_timer
и запускает его с периодом 10 мс. Ошибка PWM, timer creation или timer start
возвращает false.

app_timer framework должен быть готов до вызова.

## Общий timer

Каждый timer callback получает один timestamp через `app_timer_cnt_get()`
и передаёт его в `hsv_process(now)` и `yellow_process(now)`. Контроллеры
не создают собственные таймеры. Одинаковая временная точка упрощает
согласование обоих алгоритмов.

## Делегирование

RGB/HSV set/get функции напрямую делегируются `leds_pwm`.
`lc_start_hsv_change()` и `lc_stop_hsv_change()` управляют HSV controller.
`lc_set_yellow_pattern()` проверяет initialized state и делегирует yellow
controller.

## Зависимости и границы

Использует [leds_pwm](../../tools/leds/leds_pwm.md),
[leds_control_hsv](leds_control_hsv.md),
[leds_control_yellow](leds_control_yellow.md) и app_timer.
Не знает режимов приложения и не сохраняет цвет во Flash.
