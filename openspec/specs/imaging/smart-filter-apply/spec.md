# imaging/smart-filter-apply Specification

## Purpose
Applying a Filter-menu filter or a Filter Gallery stack to a Smart Object as a
non-destructive Smart Filter: the Pictura-only generic record, the selection as
the filter mask, the disabled commands, the dialog preview, undo, and save.

## Requirements

### Requirement: A filter on a Smart Object becomes a Smart Filter

Applying a Filter-menu filter to an embedded Smart Object SHALL append a
non-destructive Smart Filter carrying the filter's kind and full-resolution
parameters, and SHALL NOT change the layer's proxy pixels. Applying the same
filter again SHALL append a second entry rather than replace the first. Last
Filter SHALL append in the same way. A linked or legacy placed Smart Object
SHALL refuse the filter, and no destructive filter path SHALL write a Smart
Object's pixels.

#### Scenario: A filter appends a Smart Filter [sfa_append]

- **WHEN** `pictura-render::apply_appends_and_keeps_proxy` and
  `tst_smart_filter_apply::filterMenuAppendsSmartFilter` apply Gaussian Blur
  twice to an embedded Smart Object
- **THEN** the object carries two Smart Filter entries, the proxy pixels are
  unchanged, and the composite shows the blur

#### Scenario: Last Filter appends [sfa_last_filter]

- **WHEN** `pictura-app::last_filter_appends` applies a filter to a Smart
  Object and re-applies it as Last Filter
- **THEN** the object carries two entries

#### Scenario: An ineligible object is refused [sfa_refuse]

- **WHEN** `pictura-render::refuses_ineligible` and
  `pictura-app::pixel_target_refuses_smart_object` apply a filter to a linked
  Smart Object, a legacy placed layer, or a raster layer through the smart op,
  and through the destructive path to a Smart Object
- **THEN** each call is refused and the layer is unchanged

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

### Requirement: Applying a Smart Filter deselects

When a Smart Filter commit succeeds, the live pixel selection SHALL be cleared as Deselect does: the selection marquee is removed and the previous selection is kept so Reselect can restore it. A refused apply or a cancelled preview SHALL leave the selection unchanged.

#### Scenario: Commit deselects after using the selection [sfa_deselect_after_apply]

- **WHEN** Gaussian Blur is applied with the left half selected
- **THEN** the filter mask uses the selection coverage and the live selection is cleared, with Reselect able to restore it

### Requirement: The generic Smart Filter record

The system SHALL store a Smart Filter it does not model as a Pictura-only
record (`filterID` "PTFL") whose options list the steps' catalogue kinds and
slots and whether the entry is a Filter Gallery stack, and whose name is the
catalogue label without its ellipsis, or "Filter Gallery". Rendering the record
SHALL produce the same pixels as the destructive filter over the same source.
A record naming an excluded or unknown kind, or a malformed record, SHALL be
undecodable, so the layer falls back to its proxy.

#### Scenario: The record round-trips [sfa_record_round_trip]

- **WHEN** `pictura-codec::steps_round_trip` and
  `pictura-codec::gallery_flag_round_trips` encode a stack and decode it
- **THEN** the kinds, slots, and gallery flag are unchanged

#### Scenario: A malformed record decodes to nothing [sfa_record_malformed]

- **WHEN** `pictura-codec::malformed_options_decode_none` decodes an empty
  buffer, a record with no steps, and one with a wrongly typed key
- **THEN** each decodes to `None`

#### Scenario: The record renders like the destructive filter [sfa_render_matches]

- **WHEN** `pictura-render::generic_record_matches_destructive_apply` renders a
  record of Gaussian Blur over a buffer with transparency
- **THEN** the pixels equal the destructive Gaussian Blur of the same buffer

#### Scenario: Gallery steps apply in order [sfa_gallery_order]

- **WHEN** `pictura-render::gallery_steps_apply_in_order` renders a two-step
  gallery record
- **THEN** the pixels equal the two destructive filters applied in order

#### Scenario: An excluded kind is undecodable [sfa_excluded_undecodable]

- **WHEN** `pictura-render::excluded_kind_is_undecodable` decodes a record
  naming Liquify
- **THEN** the record does not decode

### Requirement: A Filter Gallery stack is one Smart Filter

Committing a Filter Gallery stack on a Smart Object SHALL append exactly one
Smart Filter named "Filter Gallery" holding every visible effect in order.

#### Scenario: The gallery adds one entry [sfa_gallery_one_entry]

- **WHEN** `pictura-app::gallery_commits_one_entry` and
  `tst_smart_filter_apply::filterGalleryAddsOneEntry` commit a two-effect
  gallery stack on a Smart Object
- **THEN** the object gains one "Filter Gallery" entry carrying both steps

### Requirement: Commands a Smart Object cannot take are disabled

On an embedded Smart Object, the Filter menu SHALL disable Liquify, Vanishing
Point, Lens Blur, and Displace, and a direct request for one SHALL be refused
with a message to rasterize the object. Adaptive Wide Angle SHALL stay enabled:
its step carries its constraints (`imaging/adaptive-wide-angle-smart-filter`). Image >
Adjustments SHALL be disabled, except Shadows/Highlights
(`imaging/smart-filter-shadow-highlight`) and Variations
(`imaging/smart-filter-variations`), which apply as Smart Filters. A layer-mask
target SHALL keep both enabled.

#### Scenario: Excluded filters are disabled [sfa_excluded_disabled]

- **WHEN** `pictura-filters::smart_capable_excludes_cs6_list`,
  `pictura-filters::resource_kinds_are_not_smart_capable`, and
  `tst_smart_filter_apply::excludedFiltersDisabledOnSmartObject` check the
  catalogue and the Filter menu over a Smart Object
- **THEN** the four kinds are not smart-capable, every resource-reading kind
  except Adaptive Wide Angle is excluded, and their menu entries are disabled
  while Gaussian Blur and Adaptive Wide Angle are enabled

#### Scenario: Adjustments are disabled [sfa_adjustments_disabled]

- **WHEN** `tst_smart_filter_apply::adjustmentsDisabledOnSmartObject` and
  `tst_smart_filter_apply::variationEnabledOnSmartObject` select a Smart Object
- **THEN** Image > Adjustments entries other than Shadows/Highlights and
  Variations are disabled, and enabled again on a raster layer

### Requirement: The dialog preview is non-destructive

A filter dialog's preview on a Smart Object SHALL show the filter as a Smart
Filter on top of the chain without changing the document; Cancel SHALL restore
the layer exactly, and OK SHALL append exactly one entry.

#### Scenario: Cancel restores the layer [sfa_preview_cancel]

- **WHEN** `pictura-app::preview_cancel_restores_layer` and
  `tst_smart_filter_apply::previewCancelRestoresSmartObject` preview a filter
  on a Smart Object and cancel
- **THEN** the layer, its Smart Filters, and its mask equal the originals

#### Scenario: Preview then commit appends once [sfa_preview_commit]

- **WHEN** `pictura-app::preview_then_commit_appends_once` previews twice then
  commits
- **THEN** the object carries exactly one new entry

### Requirement: Applied Smart Filters survive a save

A Smart Object's applied Smart Filters and filter mask SHALL survive a save and
reopen in Pictura. Opening the file in Photoshop is unverified.

#### Scenario: Save and reopen keep the filters and the mask [sfa_save_reopen]

- **WHEN** `pictura-render::save_reopen_keeps_filters_and_mask` applies two
  filters with a selection, writes the document, and reads it back
- **THEN** the re-read object carries both entries, the same mask, and
  composites the same pixels

#### Scenario: Photoshop opens the authored Smart Filters [sfa_photoshop]

- **WHEN** a document saved with a generic Smart Filter and a mask is opened in
  Photoshop
- **THEN** the mask is shown; the generic entries are not expected to render

### Requirement: Undo and re-edit of a Smart Filter

Applying a Smart Filter SHALL record one history state that undo removes. A
generic Smart Filter whose filter has dialog parameters, and a Filter Gallery
Smart Filter, SHALL re-edit: when other Smart Filters are stacked above it the
system SHALL first show CS6's notice that they will not preview during the edit,
with a Don't show again choice that persists; then the filter's dialog (or the
Filter Gallery with the stored stack) SHALL open prefilled. While it is open
the preview SHALL show the chain up to the edited filter with the new values,
and not the filters above it. OK SHALL replace the entry in place, keeping its
position, its enable flag, and the filter mask, as one history state; Cancel
SHALL leave the chain unchanged. A filter with no dialog parameters SHALL NOT
re-edit. Camera Raw and Lens Correction keep their own re-edit.

#### Scenario: Undo removes the filter [sfa_undo]

- **WHEN** `tst_smart_filter_apply::undoRemovesSmartFilter` applies a filter to
  a Smart Object and undoes
- **THEN** the object carries no Smart Filter

#### Scenario: Generic and gallery entries re-edit [sfa_reedit_kind]

- **WHEN** `pictura-app::edit_kind_reports_generic_and_gallery` and
  `tst_smart_filter_apply::editSmartFilterEnabledForGenericEntry` ask for the
  edit kind of a generic filter, a gallery stack, and a parameterless filter
- **THEN** they report a generic dialog, the Filter Gallery, and none, and the
  stored kinds and slots read back for the prefill

#### Scenario: The preview leaves out the filters above [sfa_reedit_preview]

- **WHEN** `pictura-app::edit_preview_hides_filters_above` re-edits the lower
  of two filters, previews new values, and cancels
- **THEN** the preview chain holds only the edited filter with the new values,
  and Cancel restores both filters unchanged

#### Scenario: OK replaces the filter in place [sfa_reedit_commit]

- **WHEN** `pictura-app::edit_commit_replaces_in_place` commits new values for
  the lower of two filters with a selection active
- **THEN** the chain still holds two filters, the lower carries the new values,
  the upper is unchanged, and no mask is created

#### Scenario: A double-click reopens the dialog after the notice [sfa_reedit_dialog]

- **WHEN** `tst_smart_filter_apply::doubleClickReopensTheFilterDialog`
  double-clicks a filter row under another filter, ticks Don't show again, and
  OKs the dialog
- **THEN** the notice and the prefilled dialog appear, the choice persists, and
  the chain keeps both filters in order

### Requirement: Smart Filter mask stroke presents dirty regions

An exact Smart Filter mask stroke SHALL share its brush coverage tiles for live presentation and retain the original mask storage until commit. Region compositing SHALL limit Smart Filter mask preparation to the requested area and reuse a warm filter-chain result when only coverage changes.

#### Scenario: An exact mask stroke is painted and cancelled [sfa_live_stroke_shares_coverage]

- **WHEN** an exact stroke paints a Smart Filter mask in successive regions and is cancelled
- **THEN** the live mask shares the stroke coverage tiles and cancellation restores the original mask and canvas without a history entry

#### Scenario: A region is redrawn after filter mask changes [sfa_region_mask_mix]

- **WHEN** a region is redrawn after edits to the Smart Filter mask
- **THEN** only intersecting source pixels are prepared for the region and its output matches the corresponding portion of a full render
