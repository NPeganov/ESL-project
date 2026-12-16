# eol_detector

## Назначение

`eol_detector` отделяет заданную последовательность конца строки от
обычных байтов. Он обрабатывает EOL, разделённый между несколькими USB RX
callbacks, и не теряет байты, совпадающие с prefix EOL.

## API

```c
bool eol_detector_init(
    eol_detector_t *detector, char const *line_ending,
    data_handler_t data_handler, eol_handler_t eol_handler);
void eol_detector_process(
    eol_detector_t *detector,
    uint8_t const *received_data, size_t received_size);
```

Максимальная длина EOL — `MAX_EOL_SIZE` (4 bytes). Пустой EOL запрещён.

## Алгоритм

Каждый байт добавляется в candidate buffer. Если candidate полностью
совпадает с prefix EOL, он удерживается до получения следующего байта.
При полном совпадении вызывается EOL callback и candidate очищается.

При несовпадении находится самый длинный суффикс candidate, который является
prefix EOL. Байты до этого суффикса передаются data callback; возможный prefix
перемещается в начало буфера и сохраняется для следующего входного байта.

Такой overlap handling позволяет обнаруживать много-байтовый EOL без
преждевременной передачи его prefix как пользовательского текста.

## Зависимости

Не зависит от USB SDK или редактора. Callbacks задаются
[usb_terminal](../usb_terminal.md).
