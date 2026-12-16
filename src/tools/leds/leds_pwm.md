# leds_pwm

## Назначение

`leds_pwm` — board-specific слой между цветовыми представлениями и
универсальным [hardware/pwm](../../hardware/pwm/pwm.md). Он знает физическое
назначение LED channels, полярность платы и хранит текущее состояние цвета.

## API

```c
bool leds_pwm_init(void);
color_parameter_t leds_pwm_set_rgb(
    uint16_t red, uint16_t green, uint16_t blue);
color_parameter_t leds_pwm_set_hsv(
    uint16_t hue, uint16_t saturation, uint16_t value);
void leds_pwm_get_rgb(uint8_t *red, uint8_t *green, uint8_t *blue);
void leds_pwm_get_hsv(
    uint16_t *hue, uint8_t *saturation, uint8_t *value);
void leds_pwm_set_yellow_brightness(uint8_t brightness);
uint8_t leds_pwm_get_yellow_brightness(void);
```

## Mapping платы

| PWM channel | Board LED |
|---:|---|
| 0 | Yellow |
| 1 | Red |
| 2 | Green |
| 3 | Blue |

Pin mapping берётся из `pca10059.h`. Полярность определяется
`LEDS_ACTIVE_STATE` и передаётся в PWM driver как active-low или active-high.

## Color state

Модуль хранит RGB и HSV representations одного текущего цвета. Setter
валидирует вход, затем в critical region обновляет обе структуры и PWM
channels. RGB setter вычисляет HSV через `color_rgb_to_hsv()`; HSV setter
вычисляет RGB через `color_hsv_to_rgb()`.

Getter копирует согласованный snapshot в output pointers. Yellow brightness
хранится отдельно в процентах и переводится в 8-bit duty через
`color_percent_to_value()`.

## Зависимости и ограничения

Использует [color](../common_utils/color.md) и
[hardware/pwm](../../hardware/pwm/pwm.md). Вызывается из
[leds_control](../../hsv_picker/leds_control/leds_control.md). Не содержит
таймеров и не реализует режимы или анимацию.
