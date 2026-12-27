## Why

CS6's Info panel shows before-and-after values beneath the pointer and every
color sampler while a color adjustment is being made
(`docs/02-ui-ux/panels/info-panel.md`, criterion 10). Kooka Pictura shows the
adjusted value alone, and while a modal adjustment dialog is open the pointer
readout does not follow the pointer at all. Issue #1972 (child of #516).

## What Changes

- With Preview on in an Image > Adjustments dialog, the two color readouts and
  every sampler read `before/after`, for example `120/135`.
- While an adjustment layer is being edited in the Properties panel, the same
  readouts compare the picture when the edit began with the picture now.
- Cancel, Preview off, commit, and Esc return the readouts to single values.
- The pointer readout follows the pointer over the canvas while a dialog blocks
  the main window; the tools stay blocked.
- Both values come from one-pixel evaluations; the canvas is not re-rendered.
- A paused Properties slider drag stays one edit: the delayed commit waits for the
  mouse button to be released.

## Capabilities

### New Capabilities

- `ui/info-before-after-readouts`: before-and-after color values in the Info
  panel during an adjustment.
