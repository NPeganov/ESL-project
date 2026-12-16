# leds_control_hsv

## Назначение

`leds_control_hsv` изменяет один выбранный HSV компонент во времени.
Он получает timestamp от общего timer `leds_control`, читает/обновляет цвет
через `leds_pwm` и не создаёт собственный timer.

## API

```c
void hsv_init(void);
void hsv_start(lc_change_parameter_t parameter);
void hsv_stop(void);
void hsv_process(uint32_t now);
```

Состояния: IDLE, RUNNING, PAUSED.

## Временные алгоритмы

- Hue: полный цикл 360° за 10000 мс.
- Saturation: треугольная волна, half-cycle 5000 мс.
- Value: треугольная волна, half-cycle 5000 мс.

Для H/S/V сохраняется стартовое значение компонента. Новое значение
вычисляется из start value и накопленного active elapsed ticks. Для Hue
используется modulo 360; для S/V — modulo 200 с отражением второй половины
периода. Расчёт от исходного значения избегает накопления округлительного
дрейфа от callback к callback.

## Start, pause и resume

Повторный start того же параметра в RUNNING не сбрасывает прогресс.
Start того же параметра в PAUSED восстанавливает RUNNING и обновляет
last tick, исключая время паузы из elapsed time.

При старте другого параметра активный старый параметр сначала обновляется
до текущего timestamp. Затем читается актуальный HSV, выбирается start value
нового компонента, elapsed ticks сбрасывается и запускается новый цикл.

`hsv_stop()` сначала применяет последний elapsed interval, затем переводит
контроллер в PAUSED. Следующий start того же параметра продолжает фазу.

## Вызовы и зависимости

Использует app_timer tick helpers и
[leds_pwm](../../tools/leds/leds_pwm.md). Вызывается только общим
[leds_control](leds_control.md). Прикладной режим HUE/SATURATION/BRIGHTNESS
выбирает [hsv_picker](../hsv_picker.md).
