# Proposal: reaching-selection-transform-box

## Why

Issue #1778 (reported during review): after filling a feathered selection, the
Move tool's `Show Transform Controls` box is hidden until the selection is
cleared. Photoshop CS6 shows the box round the layer in the same state. Since
`feathered-fill-moves-whole`, a Move drag of that layer moves it whole; the box
marks what a transform acts on, so it should show and transform the whole layer
too.

## What Changes

- The controls box shows with a selection that reaches every pixel the layer
  shows (the whole-layer Move case) and is still hidden for other selections.
- Free Transform on such a layer transforms the whole layer instead of lifting
  the selected pixels, so the feathered fringe is not left behind.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `tools/move-transform-controls`: "Transform controls box on the active
  layer" allows a reaching selection.

## Impact

- `crates/pictura-app/cpp/tool_transform.cpp`,
  `crates/pictura-app/src/cxxqt_object/impl_transform/session/selection.rs`.
- No new dependencies.
