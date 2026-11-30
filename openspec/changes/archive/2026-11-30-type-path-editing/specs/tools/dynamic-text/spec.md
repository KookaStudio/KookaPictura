## MODIFIED Requirements

### Requirement: Dynamic type is sized to fill its shape

While a layer is dynamic, its type size SHALL be computed so that the text
fills the available path length, from the start marker to the end marker
(by default a closed path's circumference, or the length from the start to the
end of an open path), without overflow, clamped to 1–1296.
The size SHALL be recomputed whenever the text, character attributes, shape,
position, direction, markers, or geometry change. The Character panel's size field
SHALL be disabled for a dynamic layer.

#### Scenario: The fitted text fills the path [dt_fit]

- **WHEN** `pictura-render::dynamic_fit_fills_path` lays out a short word and
  then a long sentence dynamically on the same open path
- **THEN** in both, the text's advance is within 1% of the path length with no
  overflow, and the long sentence has the smaller size

#### Scenario: Typing refits the size [dt_fit_typing]

- **WHEN** `tst_dynamic_text::typingRefitsSize` reopens a dynamic Arch layer
  with the Type tool, types more text, and commits
- **THEN** the layer stays dynamic Arch and its stored size is smaller than
  before

#### Scenario: The Character panel locks the size [dt_size_locked]

- **WHEN** `tst_dynamic_text::characterSizeDisabled` makes a dynamic layer
  current, then plain point type
- **THEN** the Character panel's size field is disabled for the dynamic layer
  and enabled for the point type

#### Scenario: The fit spans the markers [dt_fit_markers]

- **WHEN** `pictura-render::dynamic_fit_spans_markers` fits the same text on
  an open path with no end marker and with start 50 and end 150 on a 300 px
  path
- **THEN** the second text's advance is within 1% of 100 px and its size is
  about a third of the first's
