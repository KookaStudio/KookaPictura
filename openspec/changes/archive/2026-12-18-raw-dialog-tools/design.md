# Design

- `pictura_core::RawTools` holds structured tool edits and serializes to a
  compact `PkOp` string. It is stored as a `Fltr` text key, bridged through the
  text settings format, and written as `crs:PicturaTools` in Camera Raw XMP so
  OK/Done/smart-filter settings round-trip.
- Pixel tools run in `pictura-adjust` after the global stages: spot heal/clone
  copies a nearby patch with a feathered edge; red eye uses the red-dominance
  test and darkening from the existing paint helper; local brush/graduated/
  radial entries build analytic masks and blend a per-pixel Light/WB/saturation/
  clarity adjustment. Geometry (quarter-turn rotation, straighten with
  auto-crop, normalized crop) is a bilinear resample shared by 8-bit preview
  and 16-bit raw develop; document apply uses the existing rotate/crop document
  ops.
- The dialog mirrors the tool state in C++ (`AcrToolState`) and writes `PkOp`
  on each gesture. Previews re-render through the existing bridge, so geometry
  and local tools show live. Local tool options are compact spin boxes visible
  only for the tools that use them.
- The Transform tab uses the already-modeled `PerV/PerH/PerS/PerA/PerU/PerR/
  PerX/PerY` lens keys and implements an approximate inverse keystone/rotation/
  scale mapping in the lens stage. Upright maps to approximate automatic
  corrections; this is explicitly not a lens-profile analysis.
- A Preview checkbox in the preview pane switches between the current image
  and the starting image captured on the first render.
