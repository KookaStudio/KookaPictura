# Proposal

## Why

Review of #692: dropping a Stroke on a layer that already has a Stroke replaced
it, so the same effect could not be copied onto one layer more than once. The
Layer Style dialog already lets a layer carry several instances of a
repeatable effect (`Stroke 1`, `Stroke 2`); a drag should do the same.

## What Changes

- A dragged effect of a repeatable type (Drop Shadow, Inner Shadow, Stroke,
  Color Overlay, Gradient Overlay) that the target already has is appended as
  another instance; the panel and dialog number them as they already do.
- A target at the ten-instance maximum refuses the drop.
- Non-repeatable types (Bevel & Emboss, Satin, Inner and Outer Glow, Pattern
  Overlay) still replace the target's effect. The Effects bar still replaces
  the whole effect set.

## Capabilities

### Modified Capabilities

- `ui/layers-panel`: Dragging layer effects between layers.

## Impact

`crates/pictura-render/src/document_ops/layer_ops/layer_style_drag.rs` and its
tests; one `tst_layers_effect_drag` case. No shell change: the panel already
numbers instance rows.
