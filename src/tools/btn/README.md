# btn

Подсистема разделена на два уровня:

- [btn_hw.md](btn_hw.md) — GPIO/GPIOTE и debounce.
- [btn.md](btn.md) — PRESS/RELEASE/SINGLE_PRESS/DOUBLE_PRESS/HOLD.

```text
BUTTON_1 -> GPIOTE -> btn_hw -- debounce 10 ms --> bool pressed
                                             |
                                             v
                                      btn -- 250/1000 ms --> btn_event_t
```

LFCLK и app_timer framework должны быть готовы до `btn_init()`; их
подготавливает [timer_service](../../hardware/timer_service/timer_service.md).
