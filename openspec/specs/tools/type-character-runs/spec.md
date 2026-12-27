# tools/type-character-runs Specification

## Purpose
Lets one type layer hold characters in several styles: the options bar and the
Character panel restyle the selected characters, and layout, the caret, PSD files
and recorded actions keep each run's own style.

## Requirements

### Requirement: Character settings change the selected text

In a session on horizontal type without a path, warp, or Dynamic Text, a change
in the options bar or the Character panel SHALL set only that attribute, and
only on the selected characters. With no selection it SHALL style the text typed
next at the caret. With no session it SHALL set the attribute on the whole
selected layer and keep every other difference between its runs.

#### Scenario: Resizing one word [tcr_size]

- **WHEN** the middle word of a three-word layer is selected, set to 96 px, and committed
- **THEN** only that word is 96 px, the others keep their size, and one state is recorded

#### Scenario: Other attributes [tcr_attributes]

- **WHEN** a selected word is given another font, color, tracking, and underline
- **THEN** only that word takes them, and its size is unchanged

#### Scenario: Styling at the caret [tcr_caret]

- **WHEN** a size is set with only a caret and text is typed
- **THEN** the typed text has that size and the text around it does not change

#### Scenario: Restyling the whole layer [tcr_layer]

- **WHEN** a color is set on a selected layer whose words differ in size, with no session open
- **THEN** every word takes the color and keeps its size

### Requirement: Fields show a mixed selection as blank

A field whose attribute differs within the selection SHALL be blank, and leaving
it blank SHALL change nothing. Otherwise it SHALL show the shared value.

#### Scenario: Mixed sizes [tcr_mixed_field]

- **WHEN** a selection spans two sizes and one color, and the size field is focused and left
- **THEN** the size is blank, the color shows, and no text changes

### Requirement: Runs follow their text

Typing, deleting, cutting, and pasting SHALL keep the style of the text they do
not touch. Inserted text SHALL take the style before the caret, or the style set
at the caret.

#### Scenario: Editing around a styled word [tcr_edit]

- **WHEN** text is typed before, inside, and after a styled word, and part of it is deleted
- **THEN** the remaining characters keep their styles and the lengths match the text

### Requirement: Mixed type lays out by run

A line of mixed type SHALL share one baseline, use the largest ascent, descent,
and leading of its runs, and wrap by its runs' widths. The caret, selection,
baselines, outlines, and pixels SHALL come from the same glyph positions.
Equal runs SHALL render exactly as one style.

#### Scenario: Line metrics [tcr_metrics]

- **WHEN** a 24 px line holds one 96 px word
- **THEN** the line is as tall as the 96 px word, all words share a baseline, and each line sits its own largest leading below the line above

#### Scenario: Wrapping [tcr_wrap]

- **WHEN** a word in a box is enlarged until its line no longer fits
- **THEN** the line breaks by the enlarged widths and the ink stays inside the box

#### Scenario: Caret agreement [tcr_caret_stops]

- **WHEN** caret stops are read for mixed type, including characters outside the BMP
- **THEN** there is one stop per UTF-16 boundary and each stands at its glyph's pen

#### Scenario: Equal runs are one style [tcr_uniform]

- **WHEN** text is split into runs with equal attributes
- **THEN** its pixels and saved data equal those of the unsplit text

### Requirement: Runs are stored

Runs SHALL survive undo, redo, action playback, and saving and reopening a PSD.
Editing an imported layer SHALL keep its runs and the keys Kooka Pictura does
not model.

#### Scenario: PSD round trip [tcr_psd]

- **WHEN** a layer with three fonts, sizes, and colors is saved and reopened
- **THEN** its runs, text, and pixels are the same

#### Scenario: Imported runs [tcr_import]

- **WHEN** one word of an imported two-run layer is edited
- **THEN** the other run keeps its attributes and its unmodelled keys

#### Scenario: Undo and actions [tcr_history]

- **WHEN** a word is resized, undone, redone, and replayed from a recorded action
- **THEN** each step gives the runs it gave before

### Requirement: Other type keeps one style

Vertical, warped, on-path, and Dynamic Text layers SHALL keep one style, and a
change in a session SHALL apply to all their text.

#### Scenario: Vertical type [tcr_single_style]

- **WHEN** a character of vertical type is selected and resized
- **THEN** all its text takes the size
