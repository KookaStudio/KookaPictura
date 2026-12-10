## Context

The existing mesh solver (`pictura_ops::puppet_warp`) works on 8-bit planar
`PixelBuffer`s and is consumed by `crates/pictura-app`'s workspace session.
`pictura-render` already resamples retained native stores and tiled planes for
Free Transform and Warp, and Smart Objects already accept generic Smart Filters
through `pictura_codec` and `pictura_render::smart_filter`. #1792 extends the
Puppet Warp target set without changing the mesh solve or pin semantics.

## Goals and limits

Support retained 16/32-bit RGB and Grayscale raster layers (and their ordinary
raster user masks), the active vector mask, and embedded Smart Objects. Keep the
existing 8-bit path byte-compatible. Defer Action replay and Smart Object
targets whose embedded source cannot carry a Smart Filter.

## Decisions

- **Depth-generic raster.** Generalize the mesh sampler over `u8`, `u16`, and
  `f32`. Convert samples to the unit domain for 8/16-bit and keep `f32` samples
  as stored (NaN reads as 0). Accumulate premultiplied bilinear taps in `f64`,
  then quantize with the sample type's own rule: round at 255/65535 and leave
  `f32` unclamped. The existing `Mesh::raster` remains the `u8` entry point.
  Native sources are read from `SourceChannels` when its depth matches the
  document and its rect and plane lengths match the layer; a stale store is
  refused rather than silently narrowed.
- **Native commit.** Replace the layer's color and alpha planes in the retained
  store, keep an unchanged `-2` mask plane, and set the 8-bit channels to the
  narrowed native result, matching the Free Transform writer's gate
  (`narrow(retained) == current`). A warped raster mask updates the 8-bit
  `LayerMask` and re-widens the `-2` plane when present. A color warp without a
  linked mask leaves the mask and `-2` untouched. Unmodeled raw channels are
  dropped, as the other non-translation transforms do.
- **Vector mask.** The target is the selected layer's vector mask while the
  Paths panel's Vector Mask row is active (`ActivePath::VectorMask`). The mesh
  covers the layer rect; subpath points are converted to layer-local
  coordinates, forward-mapped through the solved mesh's source triangles, then
  returned to document coordinates in 1/256-pixel units and rounded. A point
  outside every source triangle stays put. The vector mask cache is invalidated
  by replacing `subpaths`. Curves are already stored as flattened polylines, so
  the deformation is exact for the stored geometry.
- **Smart Object.** The target is one embedded Smart Object that
  `can_replace_smart_object_contents` accepts. The mesh source is
  `smart_chain_input(doc, path, smart_filters.len())`: the rendered embedded
  source with earlier filters applied, at the layer rect, in RGBA. Pins are
  stored in that source's pixel space together with its width and height, and
  rescaled to the current buffer at apply time so a later placement keeps the
  warp in register. Commit appends a Pictura-only `Puppet Warp` Smart Filter
  (a new `filterID` and descriptor options holding mode, density, expansion,
  source size, and pins) through `append_smart_filter`. The filter decoder
  solves the same mesh and warps the chain input, so the embedded source and
  earlier Smart Filters remain editable. Preview pushes the same temporary
  filter onto a cloned document.
- **Bounds.** Every target keeps the four-mebipixel source/destination ceiling,
  32-pin ceiling, vertex ceiling, and candidate-visit budget. A vector mask's
  layer rect must fit the ceiling; a Smart Object's rendered source must fit the
  ceiling. Refusals leave history and pixels untouched.
- **Action replay.** Deferred. The command keeps opening the workspace session;
  pins and options are interaction state, not script parameters. The roadmap
  tracks the remaining replay work separately.

## Risks and trade-offs

Native previews allocate dense `f32` copies inside the bounded four-mebipixel
limit; the governor reserves them before allocation. Smart Filter warping is
8-bit RGBA because the Smart Filter chain is, so native-depth Smart Objects keep
their existing 8-bit proxy behavior. A vector point outside the mesh keeps its
position, which can leave distant subpaths unmoved; this is a bounded
approximation, not Photoshop parity. A later Smart Object transform rescales
stored pins but does not re-solve a rotated or warped placement. A Smart Object
pin target outside the object placement is refused; content pushed past the
placement by an interior pin is clipped, because a Smart Filter cannot grow the
layer rect.
