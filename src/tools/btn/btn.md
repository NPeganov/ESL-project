# btn

## Назначение

`btn` преобразует подтверждённые состояния кнопки в логические события.
Он не знает GPIO, pin polarity или debounce.

## API

```c
typedef enum {
    BTN_EVENT_NONE,
    BTN_EVENT_PRESS,
    BTN_EVENT_RELEASE,
    BTN_EVENT_SINGLE_PRESS,
    BTN_EVENT_DOUBLE_PRESS,
    BTN_EVENT_HOLD
} btn_event_t;
typedef void (*btn_event_handler_t)(btn_event_t event);
void btn_init(btn_event_handler_t event_handler);
```

Callback приложения вызывается из interrupt context.

## Инициализация

`btn_init()` сохраняет callback, включает защиту от initial synthetic event,
вызывает `btn_hw_init(button_state_changed)`, создаёт два single-shot timers
и только после этого вызывает `btn_hw_start()`.

До этого должен быть выполнен `timer_service_init()`: btn создаёт app_timer
objects, но не инициализирует LFCLK или framework.

## Классификация событий

Параметры: `BTN_HOLD_TIME_MS = 250`, `BTN_DOUBLE_PRESS_TIME_MS = 1000`.

Подтверждённое нажатие формирует PRESS и запускает HOLD timer. Отпускание
формирует RELEASE, останавливает HOLD timer и, если HOLD не произошёл,
обрабатывает завершённый цикл.

Каждый короткий press-release цикл формирует SINGLE_PRESS. После первого
цикла запускается окно 1000 мс. Если второй короткий цикл завершён до
истечения окна, формируется дополнительный DOUBLE_PRESS. Если второй цикл
не уложился в окно, он начинает новое окно ожидания.

При истечении 250 мс непрерывного нажатия формируется HOLD. Ожидающее окно
DOUBLE_PRESS отменяется. Последующий RELEASE не приводит к SINGLE_PRESS.

DOUBLE_PRESS не заменяет два SINGLE_PRESS: он добавляется после второго
завершённого короткого цикла.

## Начальная синхронизация

Первое подтверждённое состояние от `btn_hw` игнорируется как пользовательское
событие. Это исключает ложный PRESS/RELEASE при запуске, в том числе когда
кнопка уже нажата.

## Контекст и ограничения

События доставляются синхронно из callback chain GPIOTE/app_timer.
Клиент не должен выполнять блокирующие операции или Flash programming
непосредственно в callback. Потребитель —
[hsv_picker](../../hsv_picker/hsv_picker.md).
