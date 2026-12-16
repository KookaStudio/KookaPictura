# imaging/smart-filter-variations Specification

## Purpose
Applying Image > Adjustments > Variations to a Smart Object as a
non-destructive Smart Filter: the menu gate, the dialog preview and commit,
the adjustment step of the Pictura-only generic record, and re-edit.

## Requirements

### Requirement: Variations on a Smart Object becomes a Smart Filter

On an embedded Smart Object in an 8-bpc document, Image > Adjustments >
Variations SHALL be enabled. Its dialog SHALL preview the adjustment as a Smart
Filter on top of the live chain, without changing the layer's proxy pixels, and
Cancel SHALL restore the layer. OK SHALL append one Smart Filter named
"Variations" as one history state, and SHALL NOT set Last Filter. A selection
active at OK SHALL become the filter mask when the object has none, as it does
for a filter. In a 16- or 32-bpc document, or in Bitmap or Indexed mode,
Variations SHALL stay disabled. A linked or legacy placed Smart Object SHALL
refuse the Smart Filter.

#### Scenario: OK appends a Variations Smart Filter [sfv_append]

- **WHEN** `pictura-app::variation_commit_appends_a_smart_filter` and
  `tst_smart_filter_apply::variationAppendsSmartFilter` apply Variations to a
  Smart Object
- **THEN** the object gains one "Variations" entry carrying the dialog's values,
  the proxy pixels are unchanged, and undo removes the entry

#### Scenario: The selection becomes the mask [sfv_mask]

- **WHEN** `pictura-app::variation_commit_takes_the_selection_as_mask` applies
  Variations to a Smart Object with a selection active and no filter mask
- **THEN** the object carries an enabled filter mask equal to the selection

#### Scenario: The preview is non-destructive [sfv_preview]

- **WHEN** `pictura-app::variation_preview_then_cancel_restores` and
  `tst_smart_filter_apply::variationPreviewCancelRestoresSmartObject` preview
  Variations on a Smart Object and cancel
- **THEN** during the preview the chain ends with the Variations record, and
  after Cancel the chain and the proxy pixels are unchanged

#### Scenario: Only smart-capable adjustments are enabled on a Smart Object [sfv_menu]

- **WHEN** `tst_smart_filter_apply::variationEnabledOnSmartObject` and
  `tst_variations::smartObjectEnabledAndNoLayerEntry` select a Smart Object in
  an 8-bpc document, then inspect a 16-bpc document
- **THEN** Variations is enabled at 8 bpc while Levels stays disabled, disabled
  at 16 bpc, and still appears in no adjustment-layer or Adjustments-panel
  entry

### Requirement: The generic record carries a Variations step

The Pictura-only generic record SHALL hold an adjustment step of kind
`variations`, whose slots are the thirteen Variations parameters in the order
the design fixes. A record with that step SHALL render the same pixels as the
destructive Variations command over the same source in the document's colour
mode. A step with the wrong number of slots, or with out-of-range or non-finite
values, and a Filter Gallery record that holds an adjustment step, SHALL be
undecodable, so the layer falls back to its proxy.

#### Scenario: The slots round-trip [sfv_slots_round_trip]

- **WHEN** `pictura-core::variations_slots_round_trip` converts parameters to
  slots and back, and converts slots of the wrong length or with an out-of-range
  value
- **THEN** the parameters are unchanged, and the bad slots give `None`

#### Scenario: The record renders like the destructive command [sfv_render_matches]

- **WHEN** `pictura-render::variations_record_matches_destructive_apply`
  renders a Variations record over a buffer with transparency
- **THEN** the pixels equal the destructive Variations of the same buffer, and
  the record is named "Variations"

#### Scenario: A bad adjustment step is undecodable [sfv_undecodable]

- **WHEN** `pictura-render::bad_variations_step_is_undecodable` decodes a record
  whose variations step has too few slots or an out-of-range value, and a
  gallery record holding a variations step
- **THEN** none of the records decodes

### Requirement: A Variations Smart Filter re-edits

Double-clicking a Variations Smart Filter row, or choosing Edit Smart Filter…
on it, SHALL reopen the Variations dialog prefilled with the stored thirteen
values. When other Smart Filters are stacked above it, CS6's stacked-filters
notice SHALL come first, as for a filter. While the dialog is open, the preview
SHALL show the chain up to the edited entry. OK SHALL replace the entry in
place, keeping its position, its enable flag, and the filter mask, as one
history state.

#### Scenario: The row reports the adjustment edit kind [sfv_reedit_kind]

- **WHEN** `pictura-app::edit_kind_reports_variations_step` asks for the edit
  kind of a Variations record, and reads its stored values
- **THEN** it reports the adjustment dialog, and the stored values round-trip

#### Scenario: OK replaces the entry in place [sfv_reedit_commit]

- **WHEN** `pictura-app::variation_edit_commit_replaces_in_place` re-edits a
  Variations entry under a Gaussian Blur and commits new values
- **THEN** the chain still holds two entries in order, and the lower one carries
  the new values

#### Scenario: A double-click reopens the dialog prefilled [sfv_reedit_dialog]

- **WHEN** `tst_smart_filter_apply::doubleClickReopensVariationDialog`
  double-clicks a Variations row, changes a value, and OKs the dialog
- **THEN** the Variations dialog opens with the stored values, the chain keeps
  one entry, and the entry carries the new values
