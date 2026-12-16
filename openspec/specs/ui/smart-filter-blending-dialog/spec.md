# ui/smart-filter-blending-dialog Specification

## Purpose
The Smart Filter Blending Options dialog: editing one Smart Filter's blend mode
and opacity with live preview, mode gating, and one undoable commit.

## Requirements

### Requirement: The Smart Filter Blending Options dialog

Choosing `Edit Smart Filter Blending Options…` on a Smart Filter row SHALL open
a dialog prefilled with that filter's stored blend mode and opacity, with a
Preview checkbox enabled. The Mode combo SHALL list the 27 layer blend modes and
SHALL disable modes the document's colour mode and bit depth disallow, as Edit >
Fade does; the bridge SHALL refuse such a mode. Opacity SHALL range from 0 to
100 percent.

#### Scenario: The dialog opens prefilled [sfbd_open_prefill]

- **WHEN** `tst_layers_smart_filters::blendingOptionsDialogOpensPrefilled` sets
  a filter to Multiply at 40% and opens Edit Smart Filter Blending Options…
- **THEN** the Mode combo shows Multiply, the opacity shows 40, and Preview is
  checked

#### Scenario: Blend modes are gated like Fade [sfbd_mode_gating]

- **WHEN** `tst_layers_smart_filters::blendingOptionsGateModes` opens the
  dialog on a Lab document and `pictura-app::blending_mode_gating_follows_document`
  checks the engine table for Lab and 32-bit documents
- **THEN** the restricted modes are disabled in the combo and refused by the
  bridge

### Requirement: Blending options preview, commit, and undo

While the dialog is open, changing Mode or Opacity with Preview checked SHALL
show the result on the canvas without recording history; unchecking Preview
SHALL restore the committed result. Cancel and closing the dialog SHALL restore
the committed result and record nothing. OK SHALL commit the filter's blend
mode and opacity to the preserved descriptor and typed view and, when they
changed, record one `Smart Filter Blending Options` history state that Undo
restores. OK without a change SHALL record no state.

#### Scenario: Preview and cancel restore the committed result [sfbd_preview_cancel]

- **WHEN** `tst_layers_smart_filters::blendingOptionsPreviewAndCancel` changes
  opacity with Preview on, toggles Preview off and on, and cancels, and
  `pictura-app::preview_and_cancel_restore_blending` previews and cancels
- **THEN** the canvas previews without history, Preview off restores, and
  Cancel restores the original image, values, and history

#### Scenario: OK commits one undoable state [sfbd_commit_undo]

- **WHEN** `tst_layers_smart_filters::blendingOptionsCommitAndUndo` sets
  Multiply at 40% and OKs, then Undo, then opens and OKs unchanged, and
  `pictura-app::apply_blending_updates_chain_and_preserved_descriptor` applies a
  change over a preview
- **THEN** one `Smart Filter Blending Options` state is recorded, Undo restores
  the values and pixels, and unchanged OK records none
