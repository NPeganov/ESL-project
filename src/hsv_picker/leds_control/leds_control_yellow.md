# leds_control_yellow

## Назначение

`leds_control_yellow` формирует индикацию выбранного режима HSV Picker.
Он управляет только яркостью отдельного жёлтого LED через `leds_pwm`.

## API

```c
void yellow_init(void);
bool yellow_set_pattern(lc_yellow_pattern_t pattern);
void yellow_process(uint32_t now);
```

## Паттерны

| Pattern | Fade in | Hold on | Fade out | Hold off | Cycle |
|---|---:|---:|---:|---:|---:|
| SLOW_BLINK | 1000 ms | 200 ms | 1000 ms | 200 ms | 2400 ms |
| FAST_BLINK | 150 ms | 50 ms | 150 ms | 50 ms | 400 ms |

OFF устанавливает brightness 0%; ON — 100%. При выборе blink pattern
яркость сразу устанавливается в 0%, сохраняется start tick и вычисляется
суммарная длина цикла.

## Расчёт

`yellow_process(now)` определяет фазу как elapsed ticks modulo cycle ticks.
В фазе fade-in яркость линейно растёт 0→100%; hold-on сохраняет 100%;
fade-out линейно уменьшает 100→0%; hold-off сохраняет 0%.

Алгоритм основан на абсолютном времени от начала паттерна, поэтому задержка
10-ms callback не накапливает фазовый дрейф. PWM обновляется только когда
рассчитанная яркость отличается от текущей.

## Зависимости

Использует app_timer tick helpers и
[leds_pwm](../../tools/leds/leds_pwm.md). Вызывается из общего
[leds_control](leds_control.md). Выбор паттерна соответствует режимам
[hsv_picker](../hsv_picker.md).
