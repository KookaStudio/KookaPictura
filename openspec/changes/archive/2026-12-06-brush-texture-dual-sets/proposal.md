# Proposal: brush-texture-dual-sets

## Why

The Brush panel still lists Texture, Dual Brush, Noise, Wet Edges, Smoothing,
and Protect Texture as disabled "not implemented yet" rows (issue #1734, split
from #492). The Control model and the other five option sets shipped in
`brush-dynamics-option-sets`; these six are what remains.

## What Changes

- `pictura-paint` gains `texture.rs`: the `TextureDynamics` and
  `DualBrushDynamics` blocks on `Dynamics`, the shared `BlendMode` list, the
  pattern sampler, and the secondary-tip trail. `StrokeConfig` gains `noise`
  and `smoothing`.
- The dab raster applies Dual Brush and Texture Each Tip to each dab's
  coverage, and the stroke-wide Texture, Wet Edges, and Noise to the
  accumulated coverage. Smoothing curves the path between samples.
- The `PaintDynamics` and `PaintTip` bridge structs carry the new fields; the
  GPU stroke declines Noise and Smoothing as it already declines Wet Edges.
- The Brush panel enables all six rows: Texture and Dual Brush pages with an
  enable checkbox and a padlock; Noise, Wet Edges, Smoothing, and Protect
  Texture as checkable toggles. Wet Edges is the existing preset flag.
- The brush preset picker turns Texture and Dual Brush off unless locked, and
  Protect Texture keeps the pattern and scale.
- Every new value persists in the tool-options JSON.

Owner decisions (2026-12-06): all six sets in one change; Adobe's closed math
is approximated and marked; the Dual Brush secondary tip is restricted to the
panel's round tips.

## Capabilities

### New Capabilities

- `tools/brush-texture-dual-sets`: Texture, Dual Brush, Noise, Smoothing, and
  Protect Texture semantics.

### Modified Capabilities

- `ui/brush-panel`: the six placeholder rows become interactive.

## Impact

- `crates/pictura-paint`: new `texture.rs`, `stroke/smoothing.rs`; `lib.rs`,
  `dynamics.rs`, `tip.rs`, `stroke.rs`, `stroke/raster.rs`,
  `stroke/dynamics.rs`.
- `crates/pictura-app`: `paint_tools` bridge, `impl_paint` GPU gates and tool
  recording, `paint_options.h`, `paint_tip.h`, `tool_options_json.cpp`,
  `panels/brush_panel`, `panels/brush_preset_picker`.
- No new dependency. No document or PSD format change.

## Provenance

`docs/07-color-painting/brush-dynamics.md` (BRU-002). Its open questions — the
Texture mode math, the Dual Brush operator, and the Brightness/Contrast ranges
— are settled here by approximation. No Adobe parity is claimed.
