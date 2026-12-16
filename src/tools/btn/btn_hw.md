# btn_hw

## Назначение

`btn_hw` — аппаратный уровень кнопки PCA10059. Он настраивает GPIO input,
GPIOTE toggle event и one-shot debounce timer. Модуль сообщает логическому
уровню только подтверждённое состояние `pressed`.

## API

```c
typedef void (*btn_hw_callback_t)(bool pressed);
void btn_hw_init(btn_hw_callback_t callback);
void btn_hw_start(void);
```

LFCLK и app_timer framework должны быть инициализированы заранее.

## Инициализация

`btn_hw_init()` сохраняет callback, создаёт one-shot timer 10 мс и
инициализирует GPIOTE, только если общий driver ещё не был инициализирован.
Pin берётся из `BUTTON_1`, pull configuration — из `BUTTON_PULL`.

`btn_hw_start()` в critical region включает GPIOTE event, считывает начальный
уровень, помечает initial state pending и запускает debounce timer. Начальный
уровень передаётся callback только после полного стабильного интервала.

## Debounce algorithm

Каждый GPIOTE edge считывает pin level как candidate, останавливает прежний
timer и запускает новый интервал 10 мс. По истечении timer pin читается
повторно. Если уровень отличается от candidate, начинается новый полный
интервал. Если совпадает, он становится подтверждённым. Callback вызывается
только при изменении подтверждённого состояния, кроме первого подтверждения,
которое используется для синхронизации.

## Состояние и контекст

Candidate state, confirmed state и initial-state flags разделяют наблюдаемое
и подтверждённое состояние. GPIOTE и app_timer callbacks выполняются в
interrupt context. Callback клиента также вызывается из debounce callback;
он должен быть коротким.

## Границы ответственности

Модуль не распознаёт single/double press и HOLD. Эти обязанности принадлежат
[btn](btn.md).
