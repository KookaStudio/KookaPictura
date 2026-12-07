# Proposal: dual-brush-sampled-tips

## Why

The Dual Brush set shipped in `brush-texture-dual-sets` with round secondary
tips only, and without CS6's Flip checkbox, because a round tip is symmetric
(issue #1752, follow-up from #1734). Sampled tips are now selectable as the
primary tip from the Brushes preset library (#493), so the secondary tip can be
one too, and Flip then has something to mirror.

## What Changes

- `pictura-paint`: `DualBrushDynamics` gains `flip` and an optional sampled
  secondary tip. `SampledTip` gains a process-wide intern so the tip rides in
  the `Copy` stroke config as a `&'static` reference. `DualTrail` stamps the
  sampled tip, mirrored left↔right when Flip is on.
- The `PaintDynamics` bridge struct gains `dual_flip` and `dual_tip` (an
  intern key). A new bridge function `intern_brush_tip` decodes a Brushes
  library row's native bytes once and returns its key and its sample size.
- The Brush panel's Dual Brush page lists the round tips followed by every
  sampled row of the Brushes library, and adds a Flip checkbox and a Use
  Sample Size button.
- The sampled secondary tip's bytes (base64), its name, and Flip persist in
  the tool-options JSON.

Owner decisions (2026-12-06): Flip mirrors every secondary stamp horizontally
(an approximation; CS6 does not document it); the tip list comes from the
Brushes library rows; the tip bytes are persisted, not a row reference; Use
Sample Size is included.

## Capabilities

- MODIFIED `tools/brush-texture-dual-sets` — Dual Brush option set.
- MODIFIED `ui/brush-panel` — Brush panel.

## Impact

`crates/pictura-paint/src/{texture.rs,stroke.rs}`,
`crates/pictura-app/src/cxxqt_object/paint_tools{.rs,/imp.rs}`,
`crates/pictura-app/cpp/{paint_options.h,paint_tip.h,tool_options_json.cpp}`,
`crates/pictura-app/cpp/panels/brush_panel.cpp`, and their tests.
