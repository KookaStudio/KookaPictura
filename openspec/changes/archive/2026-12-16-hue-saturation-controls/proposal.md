# Proposal

## Why

Issue #573 closes the Hue/Saturation parity gap recorded as `ADJ-3`: the
dialog disables Colorize and has no colour-range band handles, eyedroppers, or
on-image adjustment tool. The PSD `hue2` block already carries the Colorize
flag, colorization triple, and six range-band records, but the engine, codec,
and shell do not use them.

## What Changes

- Model Colorize as an absolute HSL recolour with the PSD `hue2` flag and
  colorization triple, seeded from the foreground hue when enabled.
- Round-trip Colorize and custom range-band geometry through `hue2`.
- Add the dialog's ColorRangeBar with four draggable range handles, dynamic
  range names, Eyedropper / Add To Sample / Subtract From Sample tools, and
  the on-image saturation/hue drag tool.
- Add Colorize-capable Sepia and Cyanotype built-in presets.
- Expose Colorize editing in the Properties panel.

## Capabilities

### New Capabilities

- `imaging/hue-saturation-model`: Colorize and range-band parameter model,
  validation, and PSD `hue2` round-trip.
- `ui/hue-saturation-controls`: dialog and Properties panel controls for
  Colorize, range-band editing, eyedroppers, on-image tool, and presets.

## Impact

`pictura-adjust` gains Colorize math and validation; `pictura-codec` encodes
and decodes the Colorize flag/triple and range bands; `pictura-render` exposes
the controls, built-ins, and band helpers; the Qt dialog and Properties panel
gain the new widgets and canvas tools.
