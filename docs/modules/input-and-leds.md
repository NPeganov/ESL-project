# Ввод, LED и системные сервисы

## Кнопка: btn и btn_hw

### btn_hw — аппаратный уровень

`btn_hw` настраивает `BUTTON_1` платы PCA10059 через GPIOTE и устраняет дребезг с помощью one-shot app_timer (10 мс). Каждый GPIO edge обновляет кандидат состояния и перезапускает debounce timer. По истечении интервала физический вход читается повторно; если уровень изменился, интервал начинается заново. В callback верхнего уровня передаётся только подтверждённый `bool pressed`.

`btn_hw_init(callback)` создаёт timer и настраивает GPIOTE. `btn_hw_start()` включает GPIO events и подтверждает начальное состояние. Первое подтверждённое состояние после старта используется для синхронизации и не считается пользовательским нажатием.

### btn — логический уровень

`btn` получает подтверждённое состояние от `btn_hw` и формирует события:
- `PRESS` и `RELEASE`;
- `SINGLE_PRESS` после короткого цикла;
- `DOUBLE_PRESS`, если второй короткий цикл завершился менее чем через 1000 мс после первого отпускания;
- `HOLD` после 250 мс непрерывного нажатия.

При двойном нажатии второе отпускание сопровождается последовательностью `RELEASE → SINGLE_PRESS → DOUBLE_PRESS`. HOLD отменяет ожидающее окно double press; отпускание после HOLD не формирует SINGLE_PRESS. Callback вызывается из interrupt/timer context.

До `btn_init()` должен быть вызван `timer_service_init()`.

## leds_control

`leds_control` — фасад над двумя независимыми контроллерами:
- `leds_control_hsv` — изменение выбранного HSV-компонента;
- `leds_control_yellow` — паттерны жёлтого индикатора.

`lc_init()` инициализирует `leds_pwm`, сбрасывает оба контроллера и создаёт один repeated app_timer с периодом 10 мс. Каждый timer callback получает единый timestamp и вызывает `hsv_process(now)` и `yellow_process(now)`.

HSV controller поддерживает HUE rotation за 10 секунд и треугольные циклы Saturation/Value с полупериодом 5 секунд. Изменение использует накопленное активное время; пауза при отпускании не учитывается. Повторный запуск того же параметра продолжает прогресс.

Yellow controller формирует OFF, ON, slow blink и fast blink. Slow: fade-in 1000 мс, hold-on 200 мс, fade-out 1000 мс, hold-off 200 мс. Fast: 150/50/150/50 мс. Контроллер вычисляет яркость по фазе цикла, а не накапливает приращения.

## leds_pwm и hardware/pwm

`leds_pwm` связывает четыре PWM канала платы с LED:
- channel 0 — жёлтый LED;
- channel 1 — красный;
- channel 2 — зелёный;
- channel 3 — синий.

Все каналы active-low согласно board configuration. `leds_pwm` хранит кэш RGB/HSV и яркость жёлтого LED. При установке RGB вычисляет HSV, при установке HSV вычисляет RGB. Getter возвращает кэш.

`hardware/pwm` — общий драйвер nRF52840 PWM0: base clock 1 MHz, частота 1 kHz, TOP=999, четыре канала. Логическая duty шкала — 0…255. Новые duty значения записываются в volatile state и копируются в playback sequence обработчиком периферии каждые 10 мс. Аппаратный PWM продолжает работать независимо от main loop.

## Общие утилиты

### color

`color` не обращается к периферии. Он предоставляет:
- валидацию RGB (0…255) и HSV (H 0…359°, S/V 0…100%);
- диапазоны параметров;
- целочисленное преобразование RGB↔HSV;
- перевод процентов в 8-битную duty шкалу;
- encode/decode четырёхбайтового HSV payload.

### utf8_support

`utf8_support` проверяет UTF-8 code point, выполняет ограниченное преобразование ASCII и кириллических заглавных букв в нижний регистр и предоставляет функции перемещения по границам UTF-8 символов. Unicode normalization не выполняется. Модуль используется коллекцией цветов для имён и USB line editor для backspace/delete/cursor operations.

## clock_service и timer_service

`clock_service_init()` переиспользует уже инициализированный Nordic clock driver или инициализирует его, запрашивает LFCLK и ждёт его готовности. Сервис удерживает один LFCLK request на время жизни приложения.

`timer_service_init()` сначала вызывает `clock_service_init()`, затем `app_timer_init()`. Он не создаёт прикладные таймеры: каждый потребитель создаёт свои app_timer instances. В текущей прошивке timer service вызывается из `hsv_picker_init()` до запуска кнопки и LED control.
