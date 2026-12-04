## ADDED Requirements

### Requirement: Every implemented command has an enablement row

The command catalogue SHALL carry exactly one enablement row for every implemented command and no row for an unknown id. A row SHALL state whether the command needs a document, a writable document, a selection, an active layer kind, a minimum layer count, and the colour modes and bit depths it accepts, and SHALL record whether the rule is sourced from the CS6 Help or approximated. A command that works without a document SHALL carry an explicit empty row.

#### Scenario: Table covers the catalogue [me_coverage]
- **WHEN** the catalogue and the enablement table are compared
- **THEN** every implemented command has one row and every row names a catalogue command

#### Scenario: Document-free commands stay enabled [me_no_document]
- **WHEN** no document is open
- **THEN** File > New, File > Open and Edit > Preferences > General are enabled and Image > Image Size, Select > All and Layer > New > Layer are disabled

### Requirement: The registry combines the matrix with providers

A command SHALL be enabled only when it is implemented, has a handler, satisfies its enablement row against the active document, passes its enablement provider if it has one, and is not blocked. The active document's state SHALL be read once per menu refresh.

#### Scenario: Matrix and provider both apply [me_combined]
- **WHEN** a command's row is satisfied but its provider returns false
- **THEN** the command is disabled

#### Scenario: One snapshot per refresh [me_snapshot]
- **WHEN** a menu refreshes with a document open
- **THEN** the document state is queried once for all commands

### Requirement: Help-documented greying holds

The rows SHALL reproduce the greying cases the CS6 Help states: filters other than the 32-bit-capable set disabled in 32 bits per channel, filters disabled in Bitmap and Indexed Color, Image > Mode > Indexed Color disabled for 16-bit and 32-bit documents, selection-only commands (Select > Deselect, Select > Inverse, Select > Modify, Edit > Stroke target) disabled with no selection, and Layer > Merge Down disabled with a single layer.

#### Scenario: Filters in 32-bit [me_filter_32]
- **WHEN** a 32-bit RGB document is active
- **THEN** Filter > Blur > Gaussian Blur is enabled and Filter > Artistic > Cutout is disabled

#### Scenario: Filters in Indexed Color [me_filter_indexed]
- **WHEN** an Indexed Color document is active
- **THEN** Filter > Blur > Gaussian Blur is disabled

#### Scenario: Selection-only commands [me_selection]
- **WHEN** an RGB document with no selection is active
- **THEN** Select > Deselect, Select > Inverse and Select > Modify > Feather are disabled, and they are enabled after Select > All

#### Scenario: Merge Down needs two layers [me_merge_down]
- **WHEN** a document has only a Background
- **THEN** Layer > Merge Down is disabled

### Requirement: Disabled is greyed, not hidden

A command disabled by the matrix SHALL remain in its menu, greyed, and SHALL NOT run from its shortcut.

#### Scenario: Disabled stays visible [me_greyed]
- **WHEN** no document is open and the Image menu opens
- **THEN** Image Size… is present and disabled, and its shortcut does nothing
