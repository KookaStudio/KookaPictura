## Why

Brush and Pencil users currently have to leave the canvas or take discrete shortcut steps to change diameter (#1719).

## What Changes

Add an Alt + right drag preview with a locked pointer, anchored footprint and a diameter, hardness and opacity readout to the document canvas. Apply size and supported hardness settings on release. Keep ordinary sampling and preset selection intact.

## Capabilities

### New Capabilities

- `tools/brush-size-hud` covers the gesture, feedback and settings.

### Modified Capabilities

None.

## Impact

Qt canvas input and painting controls only. No document format, engine, dependency or Liquify changes.
