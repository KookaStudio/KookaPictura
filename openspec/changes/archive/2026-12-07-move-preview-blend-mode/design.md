# Design

## The moving image already contains its backdrop

A Normal preview can draw the cached base and then the layer source-over. A
non-Normal blend reads the backdrop per pixel, so the layer image alone cannot
be drawn source-over. Instead the preview composites the moved layer over the
document with the layer hidden and hands that whole destination rectangle to the
canvas. Drawing it with `QPainter::CompositionMode_Source` replaces the backdrop
it already contains, so the result is exact for any alpha, blend mode, and
document colour space.

## Reusing the compositor

The blend must run in the document's working colour space (16-bit precision for
16-bit RGB, working RGB for converted CMYK/Lab), which the C++ paint path does
not have. The preview builds two plain pixel layers from working-space buffers —
the hidden backdrop over the whole document, and the moving layer over its
content rect with the real blend and opacity — and composites the destination
region with `pictura_render::composite`. That reuses the one blend implementation
and its colour handling; no formula is duplicated.

## Cost

The backdrop buffer is the authoritative composite with the layer's reach
region replaced by the hidden composite, so it costs region composites of the
layer's reach, not a whole-document composite. Each drag frame composites only
the moving layer's destination rectangle (the exact preview is bounded by the
view-preview threshold). The result replaces the backdrop under the moving
image, so there is no double blend.

The preview state is invalidated for a non-Normal layer: its moving image is a
per-frame blend, not a reusable image, so the cache rule returns false and the
next press rebuilds it.

## Scope

Only one layer with a non-Normal blend takes this path. A linked set renders its
members over transparency as before, and the reduced view preview (very large
plain layers) keeps the source-over draw; both remain documented approximations.
