## MODIFIED Requirements

### Requirement: The Mode submenu reflects the document

The Bitmap, Grayscale, Indexed Color, RGB Color, CMYK Color, Lab Color,
Multichannel, Duotone, and 8/16/32 Bits/Channel entries SHALL be checkable commands. The entry for the
document's mode and the entry for its depth SHALL be checked. An entry SHALL be
enabled when the conversion is available or it is the checked entry, and
selecting the checked entry SHALL change nothing except that checked, editable Duotone opens its Options dialog. A Duotone document with unsupported options keeps the checkmark with its Options command disabled. Color Table SHALL follow the depth entries and SHALL be
enabled for an Indexed document with a current editable table. Without a
document every entry SHALL be disabled.

#### Scenario: An RGB document

- **WHEN** an 8-bit RGB document is active
- **THEN** RGB Color and 8 Bits/Channel are checked and enabled, Grayscale, Indexed Color, CMYK Color, Lab Color, Multichannel, and 16/32 Bits/Channel are enabled; Bitmap, Duotone, and Color Table are disabled

#### Scenario: An indexed document

- **WHEN** an Indexed document with a current editable palette is active
- **THEN** Color Table is enabled and opens the document palette

## ADDED Requirements

### Requirement: Duotone Options edits all active inks in one transaction

Duotone SHALL be enabled for an eligible 8-bit Grayscale document and SHALL
open editable settings on an existing supported Duotone. A layered conversion
SHALL ask for flatten confirmation. The Options dialog SHALL expose Monotone,
Duotone, Tritone and Quadtone, an ink name and color picker and transfer editor
per active ink, all applicable overprint combinations, Preview, and .ADO Load
and Save. Preview SHALL be reversible and read from the original mode state.
Acceptance SHALL commit exactly one Convert Mode history state for a changed
document. Refusal, cancellation and accepting unchanged options SHALL create
no history state.

#### Scenario: Duotone is available at eight-bit Grayscale [duo_menu_gate]
- **WHEN** the menu is inspected for RGB, 16-bit Grayscale, 8-bit Grayscale and an editable Duotone
- **THEN** only the eligible Grayscale and existing editable Duotone offer Options, and the existing Duotone menu entry is checked

#### Scenario: Ink controls follow the selected count [duo_options_controls]
- **WHEN** each type is selected and an ink color, curve and overprint combination are edited
- **THEN** the dialog shows one to four ink editors and 0, 1, 4 or 11 corresponding overprint entries and retains the selected settings

#### Scenario: Flatten confirmation and preview cancel preserve history [duo_cancel]
- **WHEN** a layered Grayscale source is offered flattening and the user cancels or backs out after preview
- **THEN** the original mode, layers, data and history remain unchanged

#### Scenario: Accepting options is one undoable edit [duo_options_undo]
- **WHEN** layered Grayscale conversion is accepted, Duotone Options is reopened and edited, or unchanged options are accepted
- **THEN** each changed operation has one Convert Mode state, Undo restores the previous document, and unchanged acceptance adds no state

#### Scenario: Recorded Duotone options replay through the same conversion [duo_replay]
- **WHEN** a recorded Duotone action with valid options is replayed on an eligible source and an invalid recorded payload is attempted
- **THEN** the valid action applies those options in one history state and the invalid request leaves the document unchanged

#### Scenario: An existing Duotone preset requires overwrite confirmation [duo_preset_overwrite]
- **WHEN** a suffixless preset filename resolves to an existing .ADO file and the user declines replacement
- **THEN** the existing file remains unchanged
