# control_decoder

## Назначение

`control_decoder` разбирает входной byte stream на обычные данные и
поддерживаемые control-key events. Состояние escape sequence сохраняется
между вызовами, поэтому ESC/CSI sequences могут приходить частями.

## API

```c
bool control_decoder_init(
    control_decoder_t *decoder,
    control_decoder_handler_t event_handler);
void control_decoder_parse(
    control_decoder_t *decoder, uint8_t const *data, size_t size);
```

События: DATA, BACKSPACE, DELETE, LEFT, RIGHT, UP, DOWN, HOME, END.

## State machine

- NORMAL: обычные bytes группируются в DATA block. ESC переводит в ESCAPE.
  BS (0x08) и DEL (0x7F) оба дают BACKSPACE.
- ESCAPE: '[' переводит в CSI; повторный ESC начинает новый escape; любой
  другой byte отменяет escape и передаётся как data (либо BACKSPACE для BS/DEL).
- CSI: десятичные параметры накапливаются до 999. Final byte завершает
  sequence; unsupported/invalid parameter suppresses event. ESC сбрасывает
  CSI и начинает новый escape.

Распознаются стрелки A/B/C/D, Home H, End F и Delete sequence `3~`.
Insert `2~` намеренно не поддерживается.

## Зависимости

Использует constants из [terminal_escape](terminal_escape.md). Вызывается
[usb_terminal](../usb_terminal.md), который направляет события в line editor
или command history.
