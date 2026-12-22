# Proposal

## Why

Issue #1952. On a 13583×5417 RGB document (73.6 Mpx), a full-canvas layer
carrying Bevel & Emboss with Texture, Inner and Outer Glow, Gradient and Color
Overlay, Satin and Drop Shadow makes zooming, moving the layer and painting on
it stall with every CPU busy. Live stack samples of the app put almost every
busy thread inside `build_layer_passes`, reached through
`layer_source::effect_passes_with`.

An effect pass is an `f32` alpha plane (plus three colour planes when per
pixel) over the layer: about 294 MB per pass on this canvas, several GB for the
layer. The layer-source cache drops any artifact larger than its whole budget,
so the whole-layer pass is never retained; a sub-region composite that misses
builds transient passes for its region and keeps nothing. Every display level
is built from level-0 region composites, so each zoom, pan back or tile
rebuild runs every effect again for the region it covers, and painting on the
layer re-runs them for each refreshed rectangle.

## What Changes

- When a layer's whole-layer passes would take more than a quarter of the
  layer-source budget, its passes are built and retained per 512 px document
  block instead: a block's passes are the region passes for that block, so
  replaying the blocks a region covers is byte-identical to the whole-layer
  pass over it.
- A block's cache key covers the layer's pixels only inside the block grown by
  the effects' change reach (the layer's tile generations there), so painting
  on the styled layer leaves blocks away from the stroke resident. Layers whose
  content is not plain tiled pixels key every block on the whole content.
- A request covering less than a quarter of a missing block (a brush
  frame's dab) builds only its part, transiently, so painting on the layer
  costs no more per frame than before.
- Pass planes are shared (`Arc`) so serving a region from blocks copies no
  pixels.
- Layers whose passes fit keep the single retained whole-layer pass.

## Measured result

`profile_block_passes` (`--release`): a 6000×3000 layer with Drop Shadow
(20 px), Outer Glow (30 px), Gradient and Color Overlay, Satin (20 px), Inner
Glow (20 px) and Bevel (30 px), at a 1 GiB source budget:

| Region composite | Before (transient passes every time) | Blocks |
|---|---|---|
| 1024² view, first | 58.6 ms | 53.2 ms (cold) |
| 1024² view, again | 49.8 ms | 24.6 ms (warm) |
| 3000×2000 view, again | 365.3 ms | 117.1 ms (warm; 273.2 ms cold) |
| 1024² view after a one-tile edit | 49.8 ms | 28.9 ms |

Revisited regions no longer pay the effects; what remains is the composite
itself. A region's first visit still builds its effects, so the first zoom-out
of a large styled document costs what it did; the display pyramid keeps the
result once built.

## Capabilities

### New Capabilities

- `compositing/effect-pass-blocks`: block-retained effect passes for large
  styled layers.

### Modified Capabilities

None.

## Impact

`pictura-render` only: `layer_source` (block lookup and footprint key),
`layer_effects::planes` (shared planes), and the GPU plan's per-pixel pass
estimate.
