# Design

## Stroke build

`build_stroke` builds the matte over the padded content rect. Two exact
shortcuts cut the work when the band is empty or local:

- If the layer has no mask and its content matte is uniformly opaque over the
  padded rect, every band formula (`dilate − M`, `M − erode`,
  `dilate − erode`) is zero, so no pass is built. An opaque canvas-sized layer
  with its stroke clipped to the canvas takes this path before allocating the
  `f32` matte.
- Otherwise, the non-zero matte bounds are found and the build rect is cropped
  to those bounds grown by the stroke size, clamped to the padded rect. The
  max/min filters then run on that support with a clamp border; the boundary
  samples are zero outside the non-zero bounds, so the result is byte-identical
  to the padded build. A masked layer applies its mask before the bound scan.

`apply_mask` is skipped when the layer carries neither a raster nor a vector
mask.

## Move preview

No Move preview geometry changes. The styled moving image already calls the
compositor with the layer alone; once the stroke pass is empty, the opaque
single-layer composite takes the existing direct band-copy fast path, so the
level-0 press drops from effect rendering cost to plain-layer cost.
