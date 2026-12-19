# Design: Mixer Brush popup and options bar

## Shared picker mode

`BrushPresetPicker` already owns Size, Hardness, preview, and the shared tip
fields used by the Background Eraser. Treat the active tool as a mode:

- Mixer Brush: show the preview, Size, Hardness, Spacing, Angle, Roundness and
  Size Control; hide the preset grid and preset name; add a warning icon when a
  pressure-based Size Control is chosen while `hasTabletPressure()` is false.
- Background Eraser: keep the existing geometry and tolerance controls.
- Other brush tools: unchanged full picker with preset grid.

The Mixer's Size Control maps Off / Pen Pressure / Stylus Wheel to shared
`BrushDynamics::sizeControl` 0 / 2 / 4 and enables shape dynamics when needed.
Mixer `onPress`/`onMove` pass the pointer pose to `Stroke::dab`.

## Options bar order

The Mixer page keeps its existing widgets and object names for bindings, adds
buttons for brush settings, more load options, panel settings, Angle, Roundness,
and the Sample All Layers target, and lays them out in the reference order.

## Risks

- Shared `PaintOptions` means Mixer popup edits are visible to other brush tools.
- The warning reflects the controller's tablet-pressure flag; no new device
  probing is added.
