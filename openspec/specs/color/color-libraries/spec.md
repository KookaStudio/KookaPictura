# color/color-libraries Specification

## Purpose

Decode Adobe Color Book (`.acb`) spot-color libraries, share them through the
app's book registry, and let the Color Picker's Color Libraries dialog choose a
book entry and apply its color.

## Requirements

### Requirement: Adobe Color Book decoding

The codec SHALL decode Adobe Color Book (`.acb`) version-1 files with the
`8BCB` signature and RGB, CMYK, and Lab color models. Header title, prefix,
suffix, and description strings SHALL be read as big-endian UTF-16BE, `$$$/`
localization keys SHALL be reduced to their default text after `=`, and `^R`,
`^C`, and `^T` SHALL become `®`, `©`, and `™`. Each color record SHALL yield an
ink number from its trimmed six-character code, a full name of prefix plus name
plus suffix, and a CIELAB (D50) value; records with an empty name SHALL be
skipped as padding. The optional trailing `spflspot`/`spflproc` identifier
SHALL be recorded. Malformed signatures, unsupported versions or color models,
oversized input, truncation, invalid strings, and unexpected trailing bytes
SHALL return a diagnostic without panicking or reading past the input.

#### Scenario: RGB, CMYK, and Lab books decode [acb_decode_models]

- **WHEN** independently generated RGB, CMYK, and Lab `.acb` books are decoded
- **THEN** each entry has its trimmed ink number, full name, and Lab value, and empty-name padding records are skipped

#### Scenario: Header strings resolve [acb_decode_strings]

- **WHEN** a book carries localization-key title, prefix, suffix, description, and a spot/process tail
- **THEN** the book name and entry names use the resolved default text and the tail is recorded as spot or process

#### Scenario: Invalid books fail safely [acb_invalid_safe]

- **WHEN** a decoder is given a wrong signature, unknown version or model, truncated data, oversized input, or trailing garbage
- **THEN** it returns an error diagnostic and does not panic

### Requirement: Shared spot-book registry

The application SHALL provide a shared spot-book registry seeded with
independently authored sample books and no third-party catalog data. Importing
an `.acb` file SHALL validate it, add it to the registry (replacing an identical
book with the same title in place, and giving a different book with an existing
title a numeric suffix), and return its index, or return an error and leave the
registry unchanged. The registry SHALL expose book entries with sRGB colors and
a nearest-entry lookup by Lab distance.

#### Scenario: Bundled sample books are available [library_bundled]

- **WHEN** the application starts
- **THEN** the independently authored sample books decode and are listed with their entries

#### Scenario: A user book is imported [library_import_acb]

- **WHEN** a valid `.acb` file is imported or an invalid file is loaded
- **THEN** the valid book becomes selectable with its entries and the invalid file reports an error without changing the registry

#### Scenario: Nearest color lookup [library_nearest]

- **WHEN** a color is looked up in a book
- **THEN** the entry with the smallest CIELAB distance is returned

### Requirement: Color Libraries dialog

The color picker's **Color Libraries** button SHALL open a Custom Colors dialog
listing the registry's books, their patches, an ink-number field, a preview, a
Load Book action, and OK/Cancel. The dialog SHALL start on the entry nearest
the current picker color, typing an ink number or name SHALL select the
matching patch, and clicking a patch SHALL update the preview. Accepting SHALL
apply the entry's color to the picker and retain its book, ink number, and name
as spot metadata; cancelling SHALL leave the picker unchanged, and a later
manual color edit SHALL clear the metadata. The Load Book action SHALL import a
chosen `.acb` and select it, reporting an error without replacing the current
book on failure. When the registry has no books, the picker's button SHALL be
disabled with a clear message and the dialog SHALL refuse acceptance.

#### Scenario: The dialog opens on the nearest patch [color_library_dialog_open]

- **WHEN** the picker opens the Color Libraries dialog with a current color
- **THEN** the dialog lists the books and selects the entry nearest that color

#### Scenario: Ink number selects a patch [color_library_ink_select]

- **WHEN** an ink number is typed into the ink field
- **THEN** the matching patch is selected and the preview and selection follow it

#### Scenario: Accepting applies the color and metadata [color_library_accept]

- **WHEN** a patch is accepted in the dialog
- **THEN** the picker's color becomes the entry's color and the book, ink number, and name are recorded

#### Scenario: Cancelling or editing manually clears the spot selection [color_library_cancel]

- **WHEN** the dialog is cancelled or the picker color is edited manually afterwards
- **THEN** the picker color is unchanged on cancel and any recorded spot metadata is cleared on a manual edit

#### Scenario: Load Book imports an .acb [color_library_load_button]

- **WHEN** Load Book chooses a valid `.acb` file
- **THEN** the imported book appears in the book list and its entries can be selected

#### Scenario: No books are available [color_library_empty]

- **WHEN** the registry has no color books
- **THEN** the picker's Color Libraries button is disabled with a clear tooltip and the dialog cannot be accepted
