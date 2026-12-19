# Proposal: Mixer Brush popup and options bar

## Why

PR #540 review found the Mixer Brush's canvas right-click does nothing while
brush tools open the shared brush popup, and its options bar order and controls
do not match the CS6 Mixer Brush reference.

## What Changes

- Route Mixer Brush canvas right-clicks through `requestBrushPicker` and give
  the shared `BrushPresetPicker` a compact Mixer layout: preview, Size and
  Hardness rows/sliders, Spacing, Angle, Roundness, Size Control with an
  unsupported-pressure warning, and no preset grid.
- Exercise pressure, tilt, rotation, and wheel on Mixer dabs so the Size Control
  reaches strokes.
- Reorder and extend the Mixer Brush options bar: tool picker, brush tip picker,
  brush settings button, load swatch, auto Load/Clean, preset, Wet/Load/Mix/Flow,
  more-options button, panel gear, Angle, Roundness, Sample All Layers, and the
  target icon, preserving every existing binding.

## Capabilities

### New Capabilities

(none)

### Modified Capabilities

- `tools/mixer-brush-tool`: compact brush popup and options bar layout/bindings.
- `ui/canvas-context-menus`: Mixer right-click opens the shared brush popup.
- `ui/brush-preset-picker`: compact Mixer variant shares the common picker.

## Impact

- `crates/pictura-app/cpp/tool_mixerbrush.cpp`
- `crates/pictura-app/cpp/panels/brush_preset_picker.{h,cpp}`
- `crates/pictura-app/cpp/options_bar_paint.cpp`
- `crates/pictura-app/cpp/tests/tst_mixer_brush.cpp`
- `docs/03-tools/mixer-brush.md`, `docs/dev/doc-code-parity-gaps.md`, `PARITY.md`
