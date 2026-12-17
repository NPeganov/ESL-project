# C4 architecture diagrams

These diagrams describe the firmware implemented by the `workshop-8`
baseline. The model uses the same module boundaries and terminology as the
source-aligned Markdown documents in `src/`.

## System Context

The operator interacts with the device physically. A PC or serial terminal
is an external USB host; it is used for CLI interaction when the CLI is
enabled.

![System Context](01-system-context.svg)

[Open System Context SVG](01-system-context.svg)

## Container

The firmware is one deployable embedded image on the nRF52840 Dongle. The
internal boxes below represent responsibilities inside that image; they are
not separate processes or independently deployed services.

![Firmware Container](02-firmware-container.svg)

[Open Firmware Container SVG](02-firmware-container.svg)

## Components

The component view shows the main application modules, input and LED control,
and platform/shared services. It is intentionally a high-level view; detailed
internal modules are documented in the matching Markdown files under `src/`.

![Firmware Components](03-firmware-components.svg)

[Open Firmware Components SVG](03-firmware-components.svg)

## Detailed module and API diagrams

The D2 diagrams provide a lower-level view than C4: module boundaries,
function-level dependencies, public interfaces, and selected execution flows.

**Start with the [interactive D2 navigation diagram](d2/firmware-navigation.d2).**
It combines the full firmware map, HSV subsystem, HSV Picker internals, and
the button-adjustment sequence into one navigable model. Use the editor's
navigation history or reopen the index to return from a detailed board.

- [D2 diagram index and VS Code setup](d2/README.md)
- [Full firmware module map with API calls](d2/00-firmware-module-map.d2)
- [HSV subsystem module map](d2/01-hsv-module-map.d2)
- [HSV Picker internal structure](d2/02-hsv-picker-internals.d2)
- [Button adjustment and persistence sequence](d2/03-button-adjustment-and-save.d2)

The diagrams use Russian explanations and retain source-level English
identifiers and function names. They are checked against the `workshop-8`
implementation baseline.

## Dynamic views in the model

The editable Structurizr workspace also contains three dynamic views:

- `StartupSequence` — initialization order.
- `ButtonAdjustmentAndSave` — button event, HSV adjustment, and deferred
  persistence of the current color.
- `CliCommandAndPersistence` — command input, parsing, collection update,
  Flash persistence, and terminal response.

These dynamic views are currently available in the DSL workspace; static SVG
previews for them have not yet been added.

## Source of truth

The implementation baseline is the `workshop-8` branch. The detailed
module descriptions are maintained alongside the source layout:

- [End-to-end firmware description](../../src/main.md)
- [HSV Picker](../../src/hsv_picker/README.md)
- [Hardware services](../../src/hardware/README.md)
- [Shared tools](../../src/tools/README.md)
- [Editable Structurizr workspace](workspace.dsl)

The DSL is the editable architecture model. The checked-in SVG files are
static viewing copies and must be updated whenever the corresponding model
views change.
