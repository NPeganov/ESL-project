# color

## Назначение

`color` задаёт общие типы RGB/HSV, диапазоны, преобразования представлений
и четырёхбайтовый формат HSV. Модуль не управляет LED и не сохраняет данные.

## Типы и диапазоны

`color_rgb_t` содержит три uint8 channel: 0…255.
`color_hsv_t` содержит Hue uint16 (0…359), Saturation uint8 (0…100),
Value uint8 (0…100).

`color_parameter_t` обозначает успех или первый неверный компонент.
RGB проверяется в порядке R, G, B; HSV — H, S, V.
`color_get_range()` возвращает допустимый минимум и максимум.

## API

```c
color_parameter_t color_validate_rgb(uint16_t r, uint16_t g, uint16_t b);
color_parameter_t color_validate_hsv(uint16_t h, uint16_t s, uint16_t v);
color_range_t color_get_range(color_parameter_t parameter);
uint8_t color_percent_to_value(uint8_t percent);

bool color_hsv_encode(color_hsv_t const *hsv, uint8_t *data);
bool color_hsv_decode(uint8_t const *data, color_hsv_t *hsv);

color_rgb_t color_hsv_to_rgb(color_hsv_t hsv);
color_hsv_t color_rgb_to_hsv(color_rgb_t rgb);
```

## Conversion

HSV-to-RGB делит Hue wheel на шесть секторов, рассчитывает p/q/t и
масштабирует Value в 8-bit channel. При Saturation=0 получается grayscale.

RGB-to-HSV находит min/max/delta каналов. Value получается из max,
Saturation — из delta/max. Для чёрного Hue и Saturation равны нулю; для
grayscale Hue равен нулю. Hue рассчитывается по каналу max и нормализуется
в диапазон 0…359.

Проценты переводятся в 0…255 с округлением к ближайшему целому.

## Persistence encoding

`COLOR_HSV_DATA_SIZE` равен 4. Порядок байтов: Hue low byte, Hue high byte,
Saturation, Value. Encode проверяет указатели и диапазоны. Decode
восстанавливает структуру и проверяет допустимые диапазоны.

## Использование

Используется `leds_pwm`, `hsv_picker_state`, `colors_collection` и CLI.
Модуль не зависит от SDK, timers, Flash или USB.
