# Proposal

## Why

The Move tool's live preview draws the dragged pixels source-over, so a layer
with a non-Normal blend mode (Multiply, Screen, Overlay, …) previews as Normal
and snaps back to its blend on release (#832). The committed move is correct;
only the drag is wrong.

## What Changes

- A single layer whose blend mode is not Normal previews by compositing the
  moved pixels over the cached backdrop with the engine's own blend formulas,
  in the document's working colour space, for every drag frame. The result
  already contains the backdrop and is drawn with source composition, so the
  blend and opacity are exact for the whole drag.
- The preview base for such a layer is the whole document with the layer hidden,
  because the blend reads the backdrop under every destination pixel, so the
  region-composited base rule gains a non-Normal exception. Normal layers keep
  the region-composited base and the existing source-over draw.
- Linked sets and the reduced view preview keep their current behaviour; the
  change is scoped to the exact preview of one layer.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `ui/document-canvas`: the region-composited move-preview base requirement
  gains the non-Normal exception and a scenario that the preview applies the
  layer's blend mode and opacity for the whole drag.

## Impact

- New `crates/pictura-app/src/cxxqt_object/impl_transform/session/blend_preview.rs`
  caches the hidden backdrop and the moving layer and composites the destination
  rectangle per frame.
- `session/preview.rs` gains a working-space moving-layer buffer and the
  whole-document hidden backdrop buffer.
- `session/move_preview.rs`, `state.rs`, `impl_transform/mod.rs`, `bridge.rs`,
  and `bridge/imp.rs` add the blend-preview state, the cache rule, and the
  source-composition flag.
- `crates/pictura-app/cpp/image_view.{h,cpp}`, `image_view_move.cpp`, and
  `tool_move.cpp` draw the baked blend with source composition.
- Tests: a Rust unit test and a Qt Test case.
