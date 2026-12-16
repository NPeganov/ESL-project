# usb_port

## Назначение

`usb_port` — транспортный слой CDC ACM. Он доставляет принятые байты
зарегистрированному callback и предоставляет очередь асинхронной передачи.
Модуль не интерпретирует команды, строки, EOL или escape sequences.

## API

```c
typedef void (*usb_port_rx_handler_t)(
    uint8_t const *data, size_t size);

bool usb_port_init(usb_port_rx_handler_t rx_handler);
void usb_port_process(void);
bool usb_port_write(uint8_t const *data, size_t size);
```

RX buffer действителен только во время callback. Клиент должен обработать
или скопировать данные до возврата. `usb_port_write()` возвращает true,
если весь блок помещён в очередь; это не подтверждение доставки host.

## USB stack ownership

При определённом `USB_LOGGER_ENABLED` logger уже владеет USB stack.
`usb_port_init()` только добавляет CDC ACM class и использует интерфейсы и
endpoints, расположенные после logger.

Без `USB_LOGGER_ENABLED` модуль:
1. вызывает `clock_service_init()`;
2. генерирует USB serial number;
3. инициализирует app_usbd;
4. регистрирует CDC ACM class;
5. включает USB power events и обрабатывает их до старта периферии.

В standalone режиме `usb_port_process()` обрабатывает app_usbd event queue.
При совместном режиме эта функция не обслуживает stack, поскольку его
обслуживание принадлежит logger backend.

## Буферы и передача

RX и активный TX buffers имеют размер 64 байта. Программная TX queue — 1024
байта. Передача идёт contiguous chunks до 64 байт; следующий chunk запускается
по TX_DONE.

На PORT_OPEN запускается RX и продолжается передача ожидающих данных. На
PORT_CLOSE очередь и состояние TX сбрасываются. USB bus reset может привести
к повторному PORT_OPEN без предшествующего PORT_CLOSE; этот случай отдельно
сбрасывает прежнее состояние передачи.

## Зависимости и вызывающие стороны

Использует Nordic app_usbd CDC ACM и, в standalone режиме,
[clock_service](../clock_service/clock_service.md). Основной клиент —
[usb_terminal](../../tools/usb_terminal/usb_terminal.md).

## Ограничения

- Один CDC ACM instance принадлежит этому модулю.
- RX callback выполняется в контексте обработки USB event.
- Очередь конечна; при нехватке места `usb_port_write()` возвращает false.
- При закрытии порта ожидающие TX bytes отбрасываются.
- Успешная постановка в очередь не означает физическую доставку USB host.
