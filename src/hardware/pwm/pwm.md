# hardware/pwm

## Назначение

Низкоуровневая обёртка над nRF52840 PWM0 через nrfx. Драйвер предоставляет
четыре канала с единым API duty 0…255, скрывая конфигурацию периферии,
active-low polarity и формат playback sequence.

## API

```c
bool pwm_init(pwm_config_t const *config);
void pwm_set(pwm_channel_t channel, uint8_t duty);
```

`pwm_init()` принимает GPIO pin и active polarity для каждого из четырёх
каналов. После успешной инициализации все duty равны нулю.
`pwm_set()` обновляет логический duty выбранного канала. ASSERT проверяет
корректность channel и диапазон определяется типом uint8_t.

## Фиксированная конфигурация

| Параметр | Значение |
|---|---:|
| PWM instance | 0 |
| Base clock | 1 МГц |
| Output frequency | 1 кГц |
| TOP | 999 |
| Duty API | 0…255 |
| Sequence update | 10 мс |
| IRQ priority | 6 |

TOP рассчитывается как `base_clock / frequency - 1`. Драйвер использует
individual load mode и циклический playback.

## Поток обновления

`pwm_set()` сохраняет новые duty в массиве каналов. Playback event handler
периодически копирует их в структуру sequence. PWM аппаратно продолжает
генерировать сигнал между обновлениями; main loop не обслуживает каждый
период PWM.

Для continuous playback используются события окончания обеих sequence slots
nrfx. Они обслуживают один циклический буфер, а не две независимые
пользовательские последовательности.

## Полярность

Для каждого канала сохраняется active-low flag. Логическое значение duty
имеет одинаковый смысл для active-high и active-low: 0 — выключено,
255 — полностью активно. Драйвер преобразует значение в compare value и
применяет polarity bit.

## Границы ответственности

Драйвер не знает, какой канал подключён к жёлтому или RGB LED, не преобразует
HSV и не управляет паттернами. Назначение каналов выполняет
[leds_pwm](../../tools/leds/leds_pwm.md). GPIO pins и polarity поступают в
`pwm_init()` от клиента.
