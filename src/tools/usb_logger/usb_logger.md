# usb_logger

## Назначение

`usb_logger` — wrapper над Nordic logger и USB backend. Он задаёт единый
интерфейс диагностического логирования и переносит обработку deferred
messages в main loop.

## API

```c
void usb_logger_init(void);
void usb_logger_process(void);
#define log_info(...)
#define log_warn(...)
#define log_error(...)
char const *log_string(char const *text);
```

Макросы отображаются на `NRF_LOG_INFO`, `NRF_LOG_WARNING`,
`NRF_LOG_ERROR`. `log_string()` копирует временную строку в deferred log
buffer через `NRF_LOG_PUSH()`.

## Инициализация и обработка

`usb_logger_init()` вызывает `NRF_LOG_INIT(NULL)` и
`NRF_LOG_DEFAULT_BACKENDS_INIT()`.

`usb_logger_process()` сначала выполняет `LOG_BACKEND_USB_PROCESS()`,
затем `NRF_LOG_PROCESS()`. USB backend обслуживается до обработки очереди
deferred сообщений.

## USB ownership

USB logger backend владеет общей USB stack инфраструктурой, когда
`USB_LOGGER_ENABLED` включён. В этом режиме
[usb_port](../../hardware/usb_port/usb_port.md) только добавляет собственный
CDC ACM class и не инициализирует stack повторно.

## Контекст

`log_info/warn/error` помещают сообщения в deferred logger. Реальная
обработка выполняется из `usb_logger_process()` в основном цикле. Вызовы
из GPIOTE/app_timer callbacks поэтому не выполняют синхронную передачу USB.

## Зависимости и потребители

Использует Nordic nRF Log, USB backend и default backends. Используется
прикладными и сервисными модулями. Logger не владеет прикладными таймерами;
общую clock инфраструктуру подготавливают отдельные services.
