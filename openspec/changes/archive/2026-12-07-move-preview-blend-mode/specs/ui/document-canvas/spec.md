## MODIFIED Requirements

### Requirement: Region-composited move-preview base

Starting a Move-tool preview (`PictureView::begin_move_preview`) MUST NOT
composite the whole document, except when the moved layer's blend mode is not
`Normal`: that preview SHALL cache the whole document with the layer hidden,
because its blend reads a different backdrop pixel at every destination. For a
`Normal` layer it SHALL build the preview base by region-compositing only the
moved layer's clamped document rectangle with that layer hidden (`visible =
false`) against the current cached canvas. Either way it MUST NOT modify the
document's stored `composite` or the persistent cached canvas, and the base
image MUST be byte-identical to a full recomposite of the document with that
layer hidden. The base SHALL be derived from the authoritative document
composite, never from a cached full image that a region refresh has left stale.
The moved layer's image, its document-space origin, and its opacity that the
preview exposes SHALL be unchanged. A non-`Normal` layer's preview SHALL
composite the moved layer over that base in the document's working colour space
with the layer's own blend mode and opacity, for every drag frame, and SHALL
present the result so that it replaces the backdrop it already contains.

#### Scenario: The move-preview base equals a full composite with the layer hidden

- **WHEN** `begin_move_preview` runs on a document whose cached canvas is current
- **THEN** the returned base image is byte-identical to a full composite of the
  document with the topmost pixel layer hidden

#### Scenario: The preview start does not composite the whole document

- **WHEN** a Move-tool drag starts on a 4000×4000 document with a `Normal` layer
- **THEN** only the moved layer's rectangle is composited, and the document's
  stored composite and the persistent cached canvas are unchanged

#### Scenario: A stale cached image is not used for the preview base

- **WHEN** a region refresh has marked the display dirty and a Move-tool drag then
  starts
- **THEN** the preview base is built from the document composite, not from the
  stale cached image, and equals a full composite with the layer hidden

#### Scenario: A non-Normal moving layer keeps its blend for the drag

- **WHEN** a Move-tool drag runs on a layer whose blend mode is not `Normal`
- **THEN** the moving pixels are composited with that blend mode and the layer's
  opacity over the backdrop at their destination for the whole drag, and the
  release commits the same result
