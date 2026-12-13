# Proposal: brush-tip-preview-theme-ink

## Why

Issue #1830 reports that brush tip shapes disappear in the light theme. The
engine paints every brush preview as white coverage on a transparent layer, so
the tip vanishes on the light family's surfaces. It affects the Brush panel's
stroke preview, the Brush Preset picker's preview and grid thumbnails, and the
options bar's tip button shared by the Brush, Pencil, Clone Stamp, History
Brush, Eraser, and every other tool that uses a brush tip.

## What Changes

- Engine-painted brush previews are recoloured to the active family's icon ink:
  light on the dark family and dark on the light family.
- The Brush panel's stroke preview, the preset picker's preview and grid
  thumbnails, and every options-bar tip button repaint when the palette or
  style changes, so a live family switch follows.
- The preset grid's size labels use the theme's content colour instead of a
  fixed light grey.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `ui/brush-panel`: the engine stroke preview follows the theme family.
- `ui/brush-preset-picker`: the picker preview, grid thumbnails, and
  options-bar tip button follow the theme family.

## Impact

- `crates/pictura-app/cpp/paint_tip.h`: one helper that recolours an engine
  preview to the active ink.
- `crates/pictura-app/cpp/panels/brush_panel.{h,cpp}`,
  `panels/brush_preset_picker.{h,cpp}`, `options_bar.{h,cpp}`, and
  `options_bar_paint.cpp`: theme ink and palette-change refresh.
- `crates/pictura-app/cpp/tests/tst_brush_dynamics.cpp`: a light-family
  regression test covering the panel preview, the tip button, and the grid.
- No new dependencies.
