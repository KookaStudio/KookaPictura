## MODIFIED Requirements

### Requirement: The Smart Filter mask is editable through the mask target

The Smart Filter mask SHALL be editable through its synthetic mask-edit target
`<layer>/@sf` with the same coverage-document path as a raster layer mask:
`pictura_render::mask_document_coverage` SHALL produce the document-sized
grayscale coverage (treating a stored mask smaller than the canvas through its
rect and `filterMaskExtendWithWhite` value) and `write_mask_back` SHALL patch
only the edited region into the Smart Object's `filter_mask`, expanding storage only as needed and preserving all other samples and the exterior coverage. Brush, eraser, fills, filters, and adjustments
routed to that target SHALL alter the filter mask's coverage rather than the
layer's pixels, SHALL update the canvas composite through the existing Smart
Filter render path, SHALL record one undoable history state per edit, and SHALL
be undone and redone without changing layer pixels. Saving and reopening SHALL
preserve the edited coverage in PSD and PSB.

#### Scenario: Painting and filling edit the filter mask [sfa_mask_paint]

- **WHEN** a Smart Filter mask target receives a Brush stroke, an Edit > Fill,
  or an Eraser stroke
- **THEN** the filter mask's coverage changes in the painted region, the
  composite shows the filter where the mask is white and the unfiltered source
  where it is black, and the layer's proxy pixels are unchanged

#### Scenario: Filter commands edit the filter mask [sfa_mask_filter]

- **WHEN** a filter previews, commits, or cancels with the Smart Filter mask as
  the edit target
- **THEN** the preview filters the mask coverage, cancel restores it
  bit-identically, and commit keeps the filtered coverage without touching the
  layer pixels

#### Scenario: Filter mask edits undo, redo, and persist [sfa_mask_undo_persist]

- **WHEN** the filter mask is painted, undone, redone, saved, and reopened
- **THEN** undo restores the prior composite and coverage, redo restores the
  painted result, and the reopened PSD and PSB carry the same mask coverage

#### Scenario: An imported mask extends outside the canvas [sfa_retained_mask_samples]

- **WHEN** a region edit is written to a Smart Filter mask whose stored bounds extend beyond the canvas
- **THEN** the requested samples change and all other stored samples and the default exterior coverage remain intact. Bounds expand only when the edit extends beyond them
