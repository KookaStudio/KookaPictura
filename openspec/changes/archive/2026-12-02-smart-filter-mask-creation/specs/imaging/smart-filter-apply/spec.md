## MODIFIED Requirements

### Requirement: The selection becomes the filter mask

When a Smart Filter is applied with an active selection and the object has no filter mask, the apply operation SHALL use the selection's coverage and enable the mask. Editing an existing filter SHALL retain the existing mask state. An object that already has a mask SHALL keep it. Applying the first Smart Filter to an object with no mask or selection SHALL create an enabled mask that reveals the filter everywhere. Appending to an existing maskless stack without a selection SHALL leave it maskless.

#### Scenario: A selection becomes the mask [sfa_mask_from_selection]

- **WHEN** Gaussian Blur, Lens Correction, or Pictura Raw is first applied with the left half selected
- **THEN** the enabled mask uses the selection coverage and the composite filters only the left half

#### Scenario: An existing mask is kept [sfa_mask_kept]

- **WHEN** another Smart Filter is applied with a selection to an object that carries a mask
- **THEN** the original mask is unchanged

#### Scenario: The first filter creates a white mask [sfa_white_filter_mask]

- **WHEN** the first Smart Filter is applied with no selection
- **THEN** its enabled white mask reveals the filter everywhere and survives native save and reopen

#### Scenario: No selection makes no mask [sfa_no_selection]

- **WHEN** the filter mask is deleted and another filter is applied without a selection
- **THEN** the stack grows and the mask stays absent

## ADDED Requirements

### Requirement: Applying a Smart Filter deselects

When a Smart Filter commit succeeds, the live pixel selection SHALL be cleared as Deselect does: the selection marquee is removed and the previous selection is kept so Reselect can restore it. A refused apply or a cancelled preview SHALL leave the selection unchanged.

#### Scenario: Commit deselects after using the selection [sfa_deselect_after_apply]

- **WHEN** Gaussian Blur is applied with the left half selected
- **THEN** the filter mask uses the selection coverage and the live selection is cleared, with Reselect able to restore it

### Requirement: The Smart Filter mask is editable through the mask target

The Smart Filter mask SHALL be editable through its synthetic mask-edit target `<layer>/@sf` with the same coverage-document path as a raster layer mask: `pictura_render::mask_document_coverage` SHALL produce the document-sized grayscale coverage (treating a stored mask smaller than the canvas through its rect and `filterMaskExtendWithWhite` value) and `write_mask_back` SHALL patch edits back into the Smart Object's `filter_mask`, expanding a smaller mask to the canvas on its first edit. Brush, eraser, fills, filters, and adjustments routed to that target SHALL alter the filter mask's coverage rather than the layer's pixels, SHALL update the canvas composite through the existing Smart Filter render path, SHALL record one undoable history state per edit, and SHALL be undone and redone without changing layer pixels. Saving and reopening SHALL preserve the edited coverage in PSD and PSB.

#### Scenario: Painting and filling edit the filter mask [sfa_mask_paint]

- **WHEN** a Smart Filter mask target receives a Brush stroke, an Edit > Fill, or an Eraser stroke
- **THEN** the filter mask's coverage changes in the painted region, the composite shows the filter where the mask is white and the unfiltered source where it is black, and the layer's proxy pixels are unchanged

#### Scenario: Filter commands edit the filter mask [sfa_mask_filter]

- **WHEN** a filter previews, commits, or cancels with the Smart Filter mask as the edit target
- **THEN** the preview filters the mask coverage, cancel restores it bit-identically, and commit keeps the filtered coverage without touching the layer pixels

#### Scenario: Filter mask edits undo, redo, and persist [sfa_mask_undo_persist]

- **WHEN** the filter mask is painted, undone, redone, saved, and reopened
- **THEN** undo restores the prior composite and coverage, redo restores the painted result, and the reopened PSD and PSB carry the same mask coverage
