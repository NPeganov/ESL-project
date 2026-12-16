# C4 architecture diagrams

These diagrams describe the firmware implemented by the `workshop-8`
baseline. The model is maintained separately from the source-aligned Markdown
documents in `src/`, but uses the same module boundaries and terminology.

## Views

- **System Context** — the operator, the USB host, and the firmware system.
- **Container** — the single firmware image running on the nRF52840.
- **Component** — the main application modules and their dependencies.
- **Control path** — button events through HSV Picker to the physical LEDs.
- **CLI and persistence** — USB command handling and Flash-backed state.
- **Dynamic views** — startup order, button adjustment/save, and CLI command
  processing.

The firmware is one embedded application. HSV Picker, CLI, USB Terminal,
Flash Storage, and LED control are components in that image, not independent
processes or deployable services.

## Source of truth

The implementation baseline is the `workshop-8` branch. The detailed
module descriptions are maintained alongside the source layout:

- [End-to-end firmware description](../../src/main.md)
- [HSV Picker](../../src/hsv_picker/README.md)
- [Hardware services](../../src/hardware/README.md)
- [Shared tools](../../src/tools/README.md)

When code changes, update the corresponding module documentation first, then
reconcile this C4 model with those documents and the implementation.

## Rendering

The model is authored in [Structurizr DSL](workspace.dsl). It can be opened
with Structurizr Lite or rendered with the Structurizr CLI. The DSL file is
the editable source for all views; generated images are intentionally not
checked in, avoiding stale diagram exports.
