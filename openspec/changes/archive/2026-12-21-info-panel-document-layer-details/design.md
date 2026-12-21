# Design

`InfoPanel` gains three plain-text labels: `infoDocumentDetails` below the
existing `Doc:` line, and `infoLayerDetails` plus `infoLayerPixel` before the
tool hint. The panel content sits in an internal `QScrollArea` whose minimum
size hint is zero, so the taller detail rows never force the panel column's
minimum height; the panel scrolls when its dock is shorter than the content.
Document and layer metadata are rebuilt only on full refreshes
(`refreshDocumentRows`), while the layer pixel label also refreshes on cursor
movement in `refresh(false)`.

Document details use the existing bridges: dimensions and `document_ppi`,
`channels_mode` and `channels_alpha_names`, `document_depth_bits`,
`layers_api::rows` for the layer/group count, `document_size_bytes` for the
disk figure, `is_dirty`, and `file_path`. Values use `uiNumericLocale()` with
group separators omitted, matching the panel's existing numeric locale rule.
The disk size is formatted with the same K/M rule as the `Doc:` line and shows
`—` when the document has no file on disk.

The active layer comes from `active_layer_path` and one `layers_api::rows`
snapshot, whose row supplies the name, kind, shape/smart-object flags, masks,
and `transform_api::layerRect` bounds. Two free functions in
`layer_target_bridge` provide the data the snapshot does not carry:

- `layer_channel_names(view, path)` returns display labels for the layer's
  stored channels (`R`/`G`/`B`, `Gray`, `A`, `Mask`, `Real Mask`, plus
  `Vector Mask` when present).
- `layer_pixel_at(view, path, x, y)` returns `[r, g, b, a]` for the layer's
  pixel at document coordinates, reusing `helpers_composite::layer_pixel`, and
  is empty when the point is outside the layer or the layer has no pixel
  planes.

The bridge additions are registered by regenerating `verb_manifest.tsv`.
