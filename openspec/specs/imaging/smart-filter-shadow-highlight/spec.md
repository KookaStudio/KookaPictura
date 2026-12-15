# imaging/smart-filter-shadow-highlight Specification

## Purpose
Applying Image > Adjustments > Shadows/Highlights to a Smart Object as a
non-destructive Smart Filter: the menu gate, the dialog preview and commit,
the adjustment step of the Pictura-only generic record, and re-edit.

## Requirements

### Requirement: Shadows/Highlights on a Smart Object becomes a Smart Filter

On an embedded Smart Object in an 8- or 16-bpc document, Image > Adjustments >
Shadows/Highlights SHALL be enabled. Its dialog SHALL preview the adjustment as
a Smart Filter on top of the live chain, without changing the layer's proxy
pixels, and Cancel SHALL restore the layer. OK SHALL append one Smart Filter
named "Shadows/Highlights" as one history state, and SHALL NOT set Last
Filter. A selection active at OK SHALL become the filter mask when the object
has none, as it does for a filter. In a 32-bpc document, Shadows/Highlights
SHALL stay disabled.

#### Scenario: OK appends a Shadows/Highlights Smart Filter [sfsh_append]

- **WHEN** `pictura-app::shadow_highlight_commit_appends_a_smart_filter` and
  `tst_smart_filter_apply::shadowHighlightAppendsSmartFilter` apply
  Shadows/Highlights to a Smart Object
- **THEN** the object gains one "Shadows/Highlights" entry carrying the
  dialog's values, the proxy pixels are unchanged, and undo removes the entry

#### Scenario: The selection becomes the mask [sfsh_mask]

- **WHEN** `pictura-app::shadow_highlight_commit_takes_the_selection_as_mask`
  applies Shadows/Highlights to a Smart Object with a selection active and no
  filter mask
- **THEN** the object carries an enabled filter mask equal to the selection

#### Scenario: The preview is non-destructive [sfsh_preview]

- **WHEN** `pictura-app::shadow_highlight_preview_then_cancel_restores`
  previews Shadows/Highlights on a Smart Object and cancels
- **THEN** during the preview the chain ends with the Shadows/Highlights
  record, and after Cancel the chain and the proxy pixels are unchanged

#### Scenario: Only Shadows/Highlights is enabled on a Smart Object [sfsh_menu]

- **WHEN** `tst_smart_filter_apply::shadowHighlightEnabledOnSmartObject`
  selects a Smart Object in an 8-bpc document, then in a 32-bpc document
- **THEN** Shadows/Highlights is enabled at 8 bpc while Levels stays disabled,
  and Shadows/Highlights is disabled at 32 bpc

### Requirement: The generic record carries an adjustment step

The Pictura-only generic record SHALL also hold an adjustment step of kind
`shadows-highlights`, whose slots are the eleven Shadows/Highlights parameters
in the order the design fixes. A record with that step SHALL render the same
pixels as the destructive Shadows/Highlights command over the same source. A
step with the wrong number of slots, or with out-of-range values, and a Filter
Gallery record that holds an adjustment step, SHALL be undecodable, so the
layer falls back to its proxy.

#### Scenario: The slots round-trip [sfsh_slots_round_trip]

- **WHEN** `pictura-core::shadows_highlights_slots_round_trip` converts
  parameters to slots and back, and converts slots of the wrong length or
  with an out-of-range value
- **THEN** the parameters are unchanged, and the bad slots give `None`

#### Scenario: The record renders like the destructive command [sfsh_render_matches]

- **WHEN** `pictura-render::shadow_highlight_record_matches_destructive_apply`
  renders a Shadows/Highlights record over a buffer with transparency
- **THEN** the pixels equal the destructive Shadows/Highlights of the same
  buffer, and the record is named "Shadows/Highlights"

#### Scenario: A bad adjustment step is undecodable [sfsh_undecodable]

- **WHEN** `pictura-render::bad_adjustment_step_is_undecodable` decodes a
  record whose adjustment step has too few slots, and a gallery record holding
  an adjustment step
- **THEN** neither record decodes

### Requirement: A Shadows/Highlights Smart Filter re-edits

Double-clicking a Shadows/Highlights Smart Filter row, or choosing Edit Smart
Filter… on it, SHALL reopen the Shadows/Highlights dialog prefilled with the
stored values. When other Smart Filters are stacked above it, CS6's
stacked-filters notice SHALL come first, as for a filter. While the dialog is
open, the preview SHALL show the chain up to the edited entry. OK SHALL
replace the entry in place, keeping its position, its enable flag, and the
filter mask, as one history state.

#### Scenario: The row reports the adjustment edit kind [sfsh_reedit_kind]

- **WHEN** `pictura-app::edit_kind_reports_an_adjustment_step` asks for the
  edit kind of a Shadows/Highlights record, and reads its dialog block
- **THEN** it reports the adjustment dialog, and the block decodes to the
  stored values

#### Scenario: OK replaces the entry in place [sfsh_reedit_commit]

- **WHEN** `pictura-app::shadow_highlight_edit_commit_replaces_in_place`
  re-edits a Shadows/Highlights entry under a Gaussian Blur and commits new
  values
- **THEN** the chain still holds two entries in order, and the lower one
  carries the new values

#### Scenario: A double-click reopens the dialog prefilled [sfsh_reedit_dialog]

- **WHEN** `tst_smart_filter_apply::doubleClickReopensShadowHighlightDialog`
  double-clicks a Shadows/Highlights row and OKs the dialog
- **THEN** the Shadows/Highlights dialog opens with the stored amounts, and
  the chain keeps one entry
