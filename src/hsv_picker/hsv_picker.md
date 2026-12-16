# hsv_picker

## Назначение

`hsv_picker` — прикладной координатор пользовательского выбора HSV. Он
сопоставляет события кнопки режимам H/S/V, управляет жёлтым индикатором,
формирует стартовый цвет и решает, когда сохранять текущий цвет.

Модуль не реализует debounce, классификацию кнопочных жестов, временную
математику HSV, RGB/HSV conversion, PWM или физический Flash format.

## Публичный API

```c
bool hsv_picker_init(void);
void hsv_picker_start(void);

color_parameter_t hsv_picker_set_rgb(
    uint16_t red, uint16_t green, uint16_t blue);
color_parameter_t hsv_picker_set_hsv(
    uint16_t hue, uint16_t saturation, uint16_t value);

bool hsv_picker_get_hsv(color_hsv_t *hsv);
void hsv_picker_process(void);
```

Flash Storage должен быть инициализирован до `hsv_picker_init()`.
`hsv_picker_start()` вызывается только после успешной инициализации.

## Инициализация

`hsv_picker_init()` выполняет:

1. `timer_service_init()` — LFCLK и app_timer framework;
2. `lc_init()` — PWM driver, HSV/yellow controllers и общий 10 ms timer;
3. устанавливает режим `MODE_NO_INPUT` и сбрасывает флаг активного изменения;
4. вызывает `picker_state_load()`;
5. при отсутствии сохранённого ключа формирует HSV из `DEVICE_ID` и ставит
   стартовое значение в очередь сохранения;
6. передаёт начальный HSV в `lc_set_hsv()`.

Ошибка любой обязательной операции приводит к `false`.

`hsv_picker_start()` выключает жёлтый LED и вызывает
`btn_init(button_event_handler)`. Это отделяет подготовку состояния и
индикации от включения пользовательского ввода.

## Начальный цвет

В исходнике задан `DEVICE_ID = "6609"`. Последние две цифры интерпретируются
как процент полного круга Hue: `09` → `9 * 360 / 100 = 32°` после
целочисленного деления. Saturation и Value устанавливаются в 100%.

Сохранённое корректное значение имеет приоритет. Значение по DEVICE_ID
используется только при `PICKER_STATE_NOT_FOUND`. Ошибка чтения или
некорректный payload не маскируются default-значением: инициализация завершается
ошибкой.

## Режимы и события

Режимы циклически переключаются двойным нажатием:

```text
MODE_NO_INPUT -> MODE_HUE -> MODE_SATURATION
      ^                               |
      |                               v
      +----------- MODE_BRIGHTNESS ---+
```

| Режим | Параметр | Yellow pattern |
|---|---|---|
| `MODE_NO_INPUT` | Нет | `LC_YELLOW_OFF` |
| `MODE_HUE` | `LC_HUE` | `LC_YELLOW_SLOW_BLINK` |
| `MODE_SATURATION` | `LC_SATURATION` | `LC_YELLOW_FAST_BLINK` |
| `MODE_BRIGHTNESS` | `LC_VALUE` | `LC_YELLOW_ON` |

`button_event_handler()` обрабатывает:
- HOLD — вызывает `button_hold()`; если режим не NO_INPUT, запускает
  соответствующий параметр через `lc_start_hsv_change()`;
- RELEASE — останавливает изменение через `lc_stop_hsv_change()`, пишет
  итоговое значение в log и планирует сохранение;
- DOUBLE_PRESS — переключает режим и yellow pattern;
- PRESS и SINGLE_PRESS — не меняют цвет.

Флаг `m_change_active` предотвращает повторный запуск изменения до отпускания.
Параметр выбирается из текущего режима в момент HOLD.

## Изменение и сохранение цвета

`hsv_picker_set_rgb()` и `hsv_picker_set_hsv()` передают значения в
`leds_control`. При успешной валидации они планируют сохранение нового HSV
через `schedule_current_color_save()`.

При изменении кнопкой сохранение планируется на RELEASE. Сам callback не
выполняет Flash programming: он только передаёт актуальный HSV в
`picker_state_schedule_save()`.

`hsv_picker_process()` вызывает `picker_state_process()` из main loop.
Таким образом, кодирование и запись текущего HSV выполняются вне interrupt
callback.

`hsv_picker_get_hsv()` проверяет output pointer и читает согласованный HSV
snapshot через `lc_get_hsv()`.

## Зависимости и границы

- [btn](../tools/btn/btn.md) поставляет логические события.
- [leds_control](leds_control/leds_control.md) управляет изменением HSV и
  жёлтой индикацией.
- [hsv_picker_state](hsv_picker_state.md) владеет ключом текущего HSV и
  отложенной записью.
- [color](../tools/common_utils/color.md) задаёт структуры и диапазоны.
- [timer_service](../hardware/timer_service/timer_service.md) подготавливает
  app_timer framework.

CLI обращается к публичным setter/getter функциям, но не получает доступ к
внутреннему состоянию режима.
