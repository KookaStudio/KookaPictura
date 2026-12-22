## Context

`raster_layer_from_rgba` (`pictura-render`, `layer_ops/create.rs`) builds every
native-size raster layer from packed RGBA8888. Its callers are
`add_raster_layer_from_rgba` (Merge Visible, Stamp, PDF import, Load Files into
Stack) and `raster_smart_object_payload` (Place).

## Decisions

- **One mode-aware helper.** The helper takes the document's working mode
  (`Document::mode`), so every caller is covered by one branch, and the
  existing callers that hold a document pass `doc.mode`.
- **Grayscale is Rec. 601 luma.** It reuses `luma_u8`, the fallback
  `Image > Mode > Grayscale` uses without a working Gray profile. CS6 converts
  through the working Gray profile; the helper has no profile, so this is an
  approximation and is marked as one. A neutral pixel (`r == g == b`) keeps
  its value exactly, so a Merge Visible of a Grayscale composite is lossless.
- **CMYK and Lab need no mapping.** Their documents keep `ColorMode::Rgb` as
  the working mode, with the plates in the source state; the writers convert a
  layer's working RGB into the plates when it has no retained store
  (`write_cmyk.rs`, `write_layers.rs`). Round-trip tests pin this instead of a
  new mapping.

## Risks

- A working Gray profile with a non-luma response gives a slightly different
  gray than `Image > Mode > Grayscale` would. Accepted, and noted in the
  helper's doc comment.
