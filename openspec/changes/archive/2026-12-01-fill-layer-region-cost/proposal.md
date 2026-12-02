# Proposal

## Why

Issue #1680. A Gradient Fill layer made document compositing very slow. The CPU
compositor composites a large document in 64-row bands and the view in tiles,
and every band, tile, and dirty region rebuilt the gradient over the layer's
whole rect, then read only its own rows. On a canvas-sized gradient one
composite therefore generated the full gradient once per band, and a small
brush-dab region paid for the whole layer. A gradient fill on a shape also
blended its whole rect where a solid fill blends only its content box.

## What Changes

- **A gradient fill generates only the samples of the region it composites.**
  The full rect still sets the gradient geometry, so every sample is unchanged.
- **A gradient fill composites only its content box**, the box a solid fill
  already uses; outside it the mask is zero, so the output is unchanged.
- **`fill_layer_composite_profile`** (ignored) prints the whole, tile, and
  region composite cost of Gradient, Pattern, and Solid Color fills and of
  Levels and Curves layers on a small and a large document.

## Capabilities

### New Capabilities

- `compositing/fill-layer-region-cost`

## Impact

`pictura-render/src/fill.rs` (`composite_gradient_fill`). Every composite of a
document with a gradient fill does work proportional to the region composited
instead of to the layer's area once per band or tile.
