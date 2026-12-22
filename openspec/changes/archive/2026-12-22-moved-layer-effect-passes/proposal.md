# Proposal

## Why

Issue #1956, a follow-up of #1952. Moving a large styled layer rebuilds every
one of its layer effects. The effect-pass cache keys a layer's passes, and
#1952's pass blocks, on the layer's document position: `content_key` hashes
`layer.rect`, and a block key hashes the block's document rectangle. After a
move every pass and block misses, although for most effects the passes are the
same pixels shifted by the move offset. On a 13583×5417 document whose
full-canvas layer carries many effects, the composite after each Move-tool
release or arrow-key nudge rebuilds the whole layer's effects with every CPU
busy.

An arrow-key nudge of a styled layer (`translate_layer`) also declares a full
edit, and the control server's live `move_preview` recomposites the whole
document, although the move's damage, the old and new paint bounds, is
already known (#1778).

## What Changes

- A plain pixel layer whose effects read no document position keys its
  passes on its size, content and style, not its origin. A pass built at one
  origin is replayed at another shifted by the offset, sharing its planes.
- Reuse is limited to passes whose read footprint (output grown by the
  effects' reach) lies inside the canvas both where they were built and where
  they are replayed. Effect sources are clipped to the canvas, so a pass that
  met the canvas edge holds different pixels after a move; such passes are
  keyed on their absolute position and rebuilt, as today.
- Effects anchored to the document make the layer ineligible: a Gradient
  Overlay or gradient Stroke not aligned with the layer, a Bevel texture not
  linked with the layer, and shadow or glow Noise (a dither keyed by document
  coordinates). Pattern Overlay and pattern Stroke are already rebuilt on
  every call.
- Pass blocks of an eligible layer sit on a 512 px grid anchored at the
  layer's origin, so any move offset keeps the interior blocks; blocks whose
  footprint meets the canvas edge rebuild.
- An arrow-key nudge of a styled layer and a live `move_preview` refresh only
  the move's damage (old and new paint bounds), as the Move-tool commit does.

## Measured result

`profile_moved_layer` (`--release`): a 5800×2800 tiled layer on a 6000×3000
document with Drop Shadow, Outer Glow, Gradient and Color Overlay, Satin,
Inner Glow and Bevel, served from pass blocks at a 1 GiB source budget. Each
region is composited cold and warm, then after each of three moves, and
finally cold again at the last position (every pass rebuilt, as before this
change):

| Region | Cold | Warm | After a move (3 moves) | Cold after the moves (before) |
|---|---|---|---|---|
| 1024×1024 | 58.6 ms | 21.2 ms | 32.7 / 24.5 / 23.4 ms | 52.5 ms |
| 4000×2000 | 364.4 ms | 152.9 ms | 157.1 / 156.4 / 139.3 ms | 339.6 ms |

A moved layer's region now costs what a warm region does: only the blocks at
the canvas edge rebuild, and what remains is the composite itself.

## Capabilities

### New Capabilities

- `compositing/moved-layer-effect-passes`: translation reuse of a moved
  layer's effect passes, and bounded refreshes for styled-layer nudges.

### Modified Capabilities

None.

## Impact

`pictura-render`: `layer_source` (position-free keys, origin-tagged passes,
translation, layer-anchored block grid), `layer_effects` (the eligibility
test). `pictura-app`: `impl_transform::dispatch` (nudge and live-move edits).
