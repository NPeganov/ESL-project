# USB Terminal Command Prompt

## Goal

Make the USB CLI interaction visually clear by distinguishing the command entered by the user from the response produced by the device.

The current output is a sequence of commands and responses without a visual boundary:

```text
RGB 255 0 0
Color set to R=255 G=0 B=0
HSV 120 100 100
Color set to H=120 S=100 V=100
```

The proposed interaction uses a terminal prompt, for example:

```text
HSV Picker> RGB 255 0 0
Color set to R=255 G=0 B=0
HSV Picker> HSV 120 100 100
Color set to H=120 S=100 V=100
HSV Picker>
```

The prompt makes it clear where a new command should be entered. The response remains on the following line, and the next prompt marks the beginning of the next interaction.

## Responsibility and module boundary

The prompt belongs in **`usb_terminal`**, not in `hsv_picker_cli`.

- `usb_terminal` owns the terminal interaction: receiving characters, echoing input, handling editing and line endings, and presenting the input area. The prompt is part of that terminal presentation.
- `hsv_picker_cli` owns command meaning: parsing a completed line, validating command arguments through the existing color APIs, and writing the command response. It should not know how the terminal prompt is rendered.
- `hsv_picker` remains the owner of the color state and application behavior; it does not participate in prompt rendering.

This keeps the prompt independent of the particular CLI commands and avoids duplicating terminal presentation logic in the CLI.

## Prompt lifecycle

The terminal should manage the prompt as part of its line-input lifecycle:

1. When the terminal becomes ready for input, write the prompt.
2. Echo the user's typed characters after the prompt, using the existing input and editing behavior.
3. When a complete line is received, finish the input line with the terminal's normal line ending and invoke the registered line handler.
4. Allow the line handler to produce its response.
5. After the handler returns, write the next prompt.

The prompt should be written after the line handler has completed, so the command response is queued before the next prompt. This preserves the natural order of output when the terminal uses its existing TX queue.

The same lifecycle should apply regardless of the command result: successful commands, unknown commands, invalid arguments, and terminal-level invalid or overlong lines should all be followed by a fresh prompt.

The prompt should be emitted once at terminal startup and once after each completed input line. It should not be emitted for each received character or while a line is being edited.

## Interaction with input editing and history

No redesign of line editing or command history is required to add a prompt.

The prompt is a fixed prefix displayed before the current input line. Existing character echo, backspace handling, UTF-8 handling, EOL detection, and line buffering should continue to work as they do now.

If the terminal's history navigation redraws the current input line, that redraw must preserve the prompt prefix: clear/redraw the editable input area without erasing or duplicating the prompt. This is a narrow integration detail, not a reason to move history into the CLI or redesign the history subsystem.

The prompt itself should not be stored in command history. History should continue to contain commands only.

## Output formatting

Use a single consistent prompt string, initially proposed as:

```text
HSV Picker>
```

Include one trailing space after the prompt so the cursor is ready for input.

Terminal line endings should remain consistent with the existing `usb_terminal` behavior. The command response should appear on its own line, and the next prompt should begin at the start of a new line.

The CLI response text should not include the prompt. This avoids coupling command handlers to terminal UI and prevents duplicate prompts if other clients use the same CLI logic.

## Expected implementation scope

This should be a focused change rather than a broad terminal refactor.

Likely changes:

- Add a prompt definition in `usb_terminal` (or its existing configuration, if that is where terminal presentation constants are kept).
- Emit the prompt when the terminal is ready to accept input.
- Emit the next prompt after the line callback has returned.
- Check that line editing and history redraw keep the prompt intact.
- Verify that all line outcomes return to a clean prompt and that queued response text appears before it.

The main implementation work should be in `usb_terminal.c`; a header or configuration change may be needed depending on how the current terminal API exposes configuration. `hsv_picker_cli.c` should not need prompt-specific logic.

No changes should be necessary to the USB CDC ACM transport, the command grammar, color validation, or the `hsv_picker` application logic.

## Verification

Test at least the following cases on the device:

1. On terminal startup, the prompt appears once and the cursor is positioned after it.
2. Enter a successful `RGB` command; its response appears on the next line, followed by one new prompt.
3. Enter a successful `HSV` command; the same ordering is preserved.
4. Enter an unknown command and a command with an invalid parameter; each error response is followed by one new prompt.
5. Submit an empty line; the terminal returns to a fresh prompt without leaving the cursor on the previous line.
6. Exercise backspace and UTF-8 input; the prompt remains intact while editing.
7. Navigate command history, if enabled; recalled commands are redrawn after the prompt, without duplicating or erasing it.
8. Submit an overlong or otherwise invalid terminal line; the error response is followed by one new prompt.
9. Check that the response is always queued before the next prompt, with no prompt appearing in the middle of a response.

## Implementation plan: two iterations

### Iteration 1 — implement the prompt lifecycle

- Keep prompt ownership in `usb_terminal`.
- Emit the initial prompt when the USB port becomes available. Retry from the existing `usb_terminal_process()` loop while the port is not ready or the TX queue cannot accept the prompt.
- Emit the next prompt only after the registered line handler returns, so the handler's response is queued first.
- Pass the fixed prompt prefix to the line editor so full-line redraws preserve it during character input, cursor movement, deletion, and history navigation.
- Do not change the USB CDC ACM transport API or add prompt-specific behavior to `hsv_picker_cli`.

### Iteration 2 — review and harden the integration

- Remove redundant prompt-write attempts; keep retry logic in the single line-refresh path and after line-handler completion.
- Check the ordering of prompt, echoed input, line ending, command response, and next prompt.
- Confirm that prompt output is not added to command history and that all line outcomes return to the same prompt lifecycle.
- Keep this change limited to terminal presentation; do not modify command parsing, color validation, or HSV Picker behavior.

## Verification

Run the device checks listed above after both iterations. In particular, verify that opening the terminal produces exactly one prompt, typing and editing stay on the same line, and every completed line produces exactly one prompt after its response.

Hardware verification is still required; a successful Git update does not establish that the firmware has passed the device checks.

## Observed failure symptoms

The prompt implementation was tested on the device and produced the following symptoms. These observations are recorded as reported; they do not by themselves establish the root cause.

- The message `Terminal ready` is printed by picocom when it starts. It is not a message emitted by the firmware and must not be interpreted as the moment when the firmware terminal becomes ready.
- Immediately after picocom starts, before the user types anything, the device terminal displays `Unknown command`. This repeats, with additional `HSV Picker>` prompts appearing between the error messages.
- The terminal display also shows occasional stray characters, including `K`, `[`, and letters such as `U` and `d`.
- The behavior persists after reflashing the firmware with the recent diagnostic changes; it is not dependent on the user entering a command.
- USB RX diagnostics on the logger show incoming bytes spelling `HSV Picker> ` followed by CRLF, as well as other individual bytes and control-sequence fragments. These bytes are reported by the firmware's CDC ACM receive callback.
- The diagnostic log can become noisy and report dropped log messages, so the captured byte sequence is not necessarily complete.

The key constraint for further investigation is that the existing line editor was already implemented, debugged, and verified before the prompt change. It maintains the editable line state and supports cursor movement, deletion, and history navigation. The regression appeared after adding a fixed prompt prefix to that existing editor. Therefore, investigate the new prompt/prefix integration logic first. Do not redesign the editor or assume a USB transport fault without evidence.


## Revised implementation approach

The prompt is not a separate piece of terminal output with its own lifecycle state. It is the fixed prefix of the line editor's displayed line.

- `editor_refresh_line()` is the only path that renders the prompt. It redraws carriage return, prompt prefix, editable line, erase-to-end-of-line, and cursor restoration as one output sequence.
- `editor_reset()` clears the editable buffer and marks that complete display sequence as pending. This provides the initial prompt after initialization and the next prompt after command completion.
- `complete_line()` invokes the CLI line handler before resetting the editor. Consequently, the handler's response is queued before the editor's next prompt redraw.
- There is no independent `m_prompt_pending` flag and no separate `write_prompt()` function. Keeping prompt rendering and line redraw in one path avoids competing output sequences and duplicated prompt lifecycle state.

This approach preserves the already-tested editor's ownership of the displayed line. The prompt change only extends its redraw representation; it does not replace or redesign its input editing, cursor, or history logic.
