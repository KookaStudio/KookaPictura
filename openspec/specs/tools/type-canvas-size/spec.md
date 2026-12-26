# tools/type-canvas-size Specification

## Purpose
The size a user reads and sets on transformed type, and what happens to type too large for its box.

## Requirements

### Requirement: Type sizes read as they measure on the canvas

The Type options bar's size and the Character panel's size, fixed leading, and
baseline shift SHALL show the stored value times the layer's glyph scale, and a
value set there SHALL be stored divided by it. The glyph scale SHALL be the
height the type transform gives a glyph across its baseline, so rotation,
slant, and stretching along the baseline leave it at 1, and SHALL be 1 for type
on a path. The bar SHALL follow the selected layer when Free Transform or undo
changes it, and an open session when a box gesture scales its text. Leaving a
field without changing it SHALL NOT change the layer. A size SHALL show in full
even when it is past the largest size that can be entered.

#### Scenario: The scale is the glyph height [tcs_scale]

- **WHEN** the glyph scale of uneven, rotated, slanted, mirrored, and degenerate transforms is taken
- **THEN** it is the height factor, unaffected by rotation, slant, and width, and 1 for a degenerate transform

#### Scenario: The bar follows Free Transform [tcs_bar]

- **WHEN** 36 px type is stretched unevenly with Free Transform, set to 144 in the bar, and both are undone
- **THEN** the bar shows 36 times the height scale, then the layer measures 144 px in one "Edit Type Layer" state, and each undo restores the size the bar shows

#### Scenario: Untouched fields change nothing [tcs_untouched]

- **WHEN** the size and baseline shift fields of scaled type are left untouched, its tracking is edited, and its text is retyped
- **THEN** leaving the fields records no state and the stored size stays exactly 36

#### Scenario: The Character panel reads and sets scaled values [tcs_panel]

- **WHEN** size 90, leading 120, and baseline shift 12 are committed in the Character panel for scaled type
- **THEN** each is stored divided by the scale and reads back as entered

#### Scenario: Sizes past the entry limit [tcs_past_limit]

- **WHEN** a layer measuring 1500 px is selected, 2000 is entered in the bar, and new type is started
- **THEN** the bar shows 1500, the entry is refused, and the new type is 1296 px

#### Scenario: Scaling inside a session [tcs_session]

- **WHEN** type being typed is scaled with Ctrl, given a leading in the Character panel, set to 50 in the bar, and committed
- **THEN** the bar shows the scaled size when the gesture ends, the leading leaves it alone, and the committed type measures 50 px

### Requirement: Type too large for its box still commits

Committing text of which no ink fits its paragraph box or path, warped or not, SHALL keep the
text, attributes, and box in a type layer with no ink, recording the usual one
state. A click in the box SHALL reopen it, and a larger box or smaller size
SHALL show the text. Blank text SHALL still be refused.

#### Scenario: A size too tall for the box [tcs_tall]

- **WHEN** upright and rotated paragraph type is re-set at a size taller than its box, then given a taller box, then blanked
- **THEN** the layer keeps its text, size, and box with no ink, the taller box shows the text at the new size, and blanking is refused

#### Scenario: Warped text and blank first lines [tcs_tall_no_ink]

- **WHEN** warped text too tall for its box, or a blank line above a line too tall, is committed and then made smaller
- **THEN** the layer keeps its text and warp with no ink, and the smaller size shows it

#### Scenario: Committing the edit in the app [tcs_tall_edit]

- **WHEN** a 24 px paragraph layer is reopened, retyped, set to 144 px, and committed, then clicked again and set back to 24
- **THEN** one "Edit Type Layer" state holds the new text and size, the click reopens the layer, and the text shows again

#### Scenario: New type too tall for its box [tcs_tall_new]

- **WHEN** new 144 px type is typed into a box shorter than one line and committed
- **THEN** one "Horizontal Type" state adds the layer with its text

### Requirement: An open edit replaces the committed text on the canvas

While a type layer is open for editing, the canvas SHALL show only the text
being edited, whatever share of the canvas its box covers. Cancelling SHALL
show the committed text again.

#### Scenario: Resizing in a large box [tcs_no_ghost]

- **WHEN** a committed type layer, point type or in a box that covers most of the canvas, is reopened with a caret or a selected word and given another size, then cancelled
- **THEN** no copy of the committed text shows while the edit is open, and it shows again after the cancel

#### Scenario: A preview that covers the canvas [tcs_full_preview]

- **WHEN** an unrecorded preview declares damage of three quarters of the canvas or more
- **THEN** the whole display is rebuilt and matches the document
