# clock_service

## Назначение

`clock_service` централизует инициализацию Nordic clock driver и удерживает
LFCLK включённым на время работы приложения. Это общая зависимость для
app_timer и standalone USB stack.

## API

```c
bool clock_service_init(void);
```

Функция идемпотентна на уровне модуля: после успешного вызова последующие
вызовы возвращают `true`. Если driver ещё не инициализирован, вызывается
`nrf_drv_clock_init()`. Затем сервис запрашивает LFCLK и ожидает, пока
`nrf_drv_clock_lfclk_is_running()` не подтвердит готовность.

## Состояние и владение

Единственное состояние — `m_initialized`. Сервис хранит один LFCLK request
на весь срок жизни приложения. Он не предоставляет release API и не
освобождает clock после старта.

## Зависимости и вызовы

Использует `nrf_drv_clock` из nRF5 SDK. Вызывается
[ timer_service ](../timer_service/timer_service.md) перед инициализацией
app_timer, а также [usb_port](../usb_port/usb_port.md) в standalone USB режиме.

## Ограничения

Вызов ожидает готовности LFCLK в busy-wait loop. Поэтому его следует выполнять
в процессе инициализации, а не из callback или периодического обработчика.
