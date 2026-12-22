# Design

## Where the misses happen

During a Move-tool drag the document is not changed: the canvas shows a
moving image of the layer rendered at its original position, so pass lookups
during the drag hit. The layer is translated at release (`commit_move`) and on
every arrow-key nudge (`translate_layer`); the composite that follows misses
every pass and block, because the keys hash the layer's and the block's
document rectangles.

## Eligibility

`layer_effects::translation_invariant(layer, effects)` is true when the passes
depend on the layer only relative to its origin:

- plain pixel content (the set `key::footprint_key` already accepts: no group,
  adjustment, smart object or type) and no fill content;
- Transparency Shapes Layer on (off makes the canvas the effects' source);
- every enabled Gradient Overlay and gradient Stroke aligned with the layer;
  a Bevel texture, when present, linked; Noise zero on every enabled drop
  shadow, inner shadow, outer glow and inner glow (`noise_factor` dithers by
  document `x, y`).

Pattern-reading passes are already built on every call and never cached.

A vector mask's path and an unlinked raster mask do not move with the layer's
origin in its key (the path is translated and gets a new identity; an
unlinked mask stays put), so such layers key differently after a move and
rebuild; that is correct, only not reused.

## Position-free keys

`key::content_key_by` gains an origin: rectangles are hashed relative to it
(the layer's own rectangle as its size, a mask rectangle as its offset from
the layer). `relative_content_key` and `relative_footprint_key` pass the
layer's origin; the existing keys pass none and are unchanged, so the render
session and every other cache keep absolute keys. A tile footprint already
hashes tile indices local to the plane.

## The canvas edge

Every effect clips its source to the canvas (`clip_rect`, `pad_rect`) and its
output to the canvas, so a pass whose read footprint meets the canvas edge
holds pixels that depend on where the edge falls. A pass is looked up under
its position-free key only when its footprint — the layer's rectangle (whole
pass) or the block (block pass) grown by `build_reach` — lies inside the
canvas at the current origin. Every entry under a position-free key was
therefore built with an unclipped footprint, and replaying it at another
origin whose footprint is also inside the canvas gives the same pixels as a
fresh build. Any other pass keeps today's absolute key and is rebuilt after a
move.

## Origin-tagged passes

`LayerPasses` records the layer origin it was built at. A lookup under a
position-free key that returns passes built at another origin returns a
translated copy: every pass's rectangle (and every block's, for block-served
passes) shifted by the offset, sharing the `Arc` planes. Passes at the
current origin are returned as they are, so an unmoved layer allocates
nothing new.

## Layer-anchored blocks

For an eligible layer the block grid is anchored at the layer's origin
(`left + i·512`, `top + j·512`), clipped to the canvas. An interior block's
key is its rectangle relative to the layer plus its relative footprint key,
so after a move the same layer-relative blocks are found and shifted. A block
whose grown rectangle is not inside the canvas keys on its document rectangle
as before. Ineligible layers keep the document grid. Any partition of the
canvas into blocks replays byte-identically (#1952), so moving the grid
changes no pixel.

## Bounded nudge and live move

`translate_layer` and `move_preview` already compute the move's damage
through `translate_move_group`, which uses each layer's paint bounds when it
has effects (#1778). They now refresh that damage as `commit_move` does,
instead of a full edit or a full recomposite.
