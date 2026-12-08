# Spec Delta

## MODIFIED Requirements

### Requirement: Dragging with a Type tool makes paragraph type

A drag of more than four screen pixels with a Type or Type Mask tool, starting
off any type layer, SHALL open a paragraph-type session in the dragged box. A
plain click SHALL still make point type. The session SHALL draw its box from the
drag rectangle immediately, without waiting for the font to load; the text
preview MAY appear once the font is ready. The text SHALL wrap to the box: a
horizontal line SHALL break after a run of spaces before the word that would
cross the box width, a word wider than the box SHALL break between characters,
and a vertical column SHALL break at the box height. Commit SHALL add one type
layer the size of the box, recording one "Horizontal Type" / "Vertical Type"
state, and reopening it SHALL edit in the same box.

#### Scenario: Drag a box, type, and commit [para_drag_box]

- **WHEN** `tst_paragraph_type::dragMakesParagraphType` drags a 120 × 80 box with Horizontal Type, types a sentence wider than the box, commits, and reopens the layer
- **THEN** the session shows the box, the preview wraps to more than one line within the box width, the commit records one "Horizontal Type" state adding a paragraph layer whose box is the dragged box and whose rect lies within it, and the reopened session shows the same box

#### Scenario: The box appears before the font loads [para_drag_box_before_font]

- **WHEN** `tst_paragraph_type::dragBoxBeforeFontLoad` starts a session whose font is not yet loaded and drags a box
- **THEN** the dashed box matches the drag rectangle while no font load has happened, and the font loads and the text previews only after the release

#### Scenario: Wrapping in the engine [para_wrap_engine]

- **WHEN** `pictura-render::paragraph_wraps_words_and_long_words` lays out horizontal text in a narrow box and a word wider than the box, and vertical text in a short box
- **THEN** lines break after spaces, never exceed the box width, keep their trailing spaces for the caret, the long word breaks between characters, the vertical text breaks into columns of the box height, and the caret stops still number one per UTF-16 boundary
