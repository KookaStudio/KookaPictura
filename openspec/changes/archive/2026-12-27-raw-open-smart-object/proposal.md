# Proposal

## Why

Photoshop CS6 opens a raw file as a Smart Object when Shift is held on Camera Raw's Open Image button, so the develop settings stay editable after the open (`docs/10-workflow-io/camera-raw-workflow.md`, Reaching ACR). Pictura opens a raw file only as a plain 16-bit document (#1466).

## What Changes

- Shift on the Pictura Raw dialog's OK, during a raw open, opens an 8-bit RGB document with one Smart Object layer. The layer embeds the raw file's bytes and carries the develop settings as a Camera Raw smart filter. While Shift is held the button reads "Open Object".
- The Smart Object render decodes and develops an embedded raw file with those settings, including the absolute white balance and the crop and rotation.
- Double-clicking the layer's thumbnail, Edit Contents, Filter > Pictura Raw and the smart filter's own row reopen the dialog in raw mode with the stored settings. OK redevelops the layer as one history state and writes nothing outside the document.
- Export Contents writes the raw file back with its own extension.

The "Open In Photoshop As Smart Objects" workflow option stays with #633. Place and Open As Smart Object of a raw file are out of scope.

## Capabilities

### New Capabilities

- `document/raw-smart-object`: opening a raw file as a Smart Object, its render, its re-edit and its round trip.

### Modified Capabilities

- `document/raw-open`: OK opens the plain 16-bit document only without Shift.

## Impact

`pictura-codec` (smart filter marker), `pictura-render` (embedded source decode, filter chain, Pictura Raw document op), `pictura-app` (raw open jobs, dialog, Edit Contents, Export Contents), `PARITY.md` and `ROADMAP.md`. No new dependency.
