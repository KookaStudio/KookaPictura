# Design

## Baking unfaithful layers

`level_pixels` keeps its faithful path. When `FilterProxy::reduces_faithfully`
is false above level 0, `baked_unfaithful` clones the document and walks the
visible tree (hidden subtrees draw nothing). Each visible leaf whose effects or
content route `FilterProxy` rejects is replaced by a plain pixel layer:

- Its reach is `layer_paint_bounds` clamped to the canvas, or
  `damage::type_ink_influence` for a type layer with a raster alpha.
- The layer is rendered alone over its reach through the compositor in a
  scratch document carrying the original document's profile, pattern library,
  global light, and type stylesheet. Opacity, fill, blend mode, Blend If, and
  clipping are neutralized for that render; the replacement keeps them, so
  blending against the reduced backdrop still uses the layer's own attributes.
  The mask and vector mask are baked into the raster and cleared on the
  replacement; effects, live type, smart-object content, and fill content are
  replaced by their pixels.
- The resulting document is checked with `FilterProxy::reduces_faithfully`; if
  it still would not reduce faithfully, or a visible group itself carries
  effects, the caller falls back to the exact full-resolution composite and
  halving.

## Approximation

The baked raster is reduced by `FilterProxy`'s straight-channel box reduction,
and the layer renders alone over transparency, so the result is approximate
where an effect or blend reads the layers below and at antialiased edges. It is
a Move preview only; the display tiles rebuild the exact pyramid. The code
carries a `ponytail:` note naming the ceiling and the spec marks the reduction
as approximate.
