# timer_service

## Назначение

`timer_service` подготавливает Nordic `app_timer` framework после того,
как LFCLK гарантированно запущен. Он не создаёт таймеры конкретных подсистем.

## API

```c
bool timer_service_init(void);
```

Повторный вызов после успешной инициализации возвращает `true`.
При первом вызове модуль выполняет `clock_service_init()`, затем
`app_timer_init()`. Ошибка любого этапа возвращает `false`.

## Владение и зависимости

Состояние представлено флагом `m_initialized`. LFCLK request принадлежит
[clock_service](../clock_service/clock_service.md); app_timer framework
инициализируется здесь один раз.

После инициализации клиенты создают собственные таймеры:
- [btn_hw](../../tools/btn/btn_hw.md) — debounce;
- [btn](../../tools/btn/btn.md) — HOLD и double press;
- [leds_control](../../hsv_picker/leds_control/leds_control.md) — общий
  периодический таймер.

## Ограничения

`timer_service_init()` должен быть вызван до создания любого app_timer
объекта приложения. Сервис не выполняет polling и не обрабатывает события
таймеров.
