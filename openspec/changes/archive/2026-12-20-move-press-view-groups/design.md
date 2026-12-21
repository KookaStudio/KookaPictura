# Design

## Members and content

`view_preview` takes one or more paths. Every member must be a pixel or shape
layer that is not type, a smart object, a group, or adjustment content; a mask,
vector mask, or layer effects are allowed. A member's reach is its
`content_influence` when it is a shape or has effects (its paint reaches past
its pixels), else its `content_rect`. The content is the members' union; the
4 MP threshold, the marching ants, the moving region, and `follow` all use it.

## Moving image

One member keeps `moving_layer_pixels`: the raw channels when they are the
layer's whole appearance, else the layer composited alone with its opacity and
blend neutralized, so the canvas applies the opacity once. Its effect sizes are
scaled by the level for every rendered layer, not only for shapes.

Several members are composited together over the region, each keeping its own
opacity and blend, as `rendered_move_group` does at full resolution, so the
preview opacity is 255. A member whose blend reads the layers below previews
over transparency, as before (`rendered_move_group`'s ponytail).

At level 0 a plain single layer is read with `layer_buffer_within`: the region is
inside the layer rect, so the crop is the reduced copy at scale 1 without its
copy of every plane.

## Backdrop and above-layer patch

The backdrop document hides every member and drops their planes. Above level 0
it is reduced with `FilterProxy` when `reduces_faithfully` holds for it, as
before. Otherwise `composite_region_level` composites the patch at full
resolution in chunks and halves it to the level, byte-identical to the display
pyramid, so the backdrop is exact for any content. Its premultiplied output is
unpremultiplied into the straight sRGB the lazy commit's stand-in paints.
`above_patch` uses the same rule.

The exact path costs the on-screen patch at full resolution, which at fit is the
layer's whole on-screen content. That is the same order as the old whole
backdrop, so it is measured in `move_gesture_profile`
(`unfaithful backdrop at fit`).

## Small groups

`rendered_move_group` composites the union rect clamped to the canvas with a
region request instead of the whole document and then cropping.

## Alternatives

- Parallelising the whole-document builds: 2–4× faster, but still scales with
  the document.
- Building the backdrop from the display pyramid: the tiles include the moving
  layer, so the backdrop would still need a composite.
