# tools/make-work-path Specification

## Purpose
Converts the selection into the Work Path (Paths panel Make Work Path): the traced
edge is fitted with cubic Béziers within a tolerance, as one undoable command.

## Requirements

### Requirement: Selection traced into a path

Make Work Path SHALL convert the selection's 50 % coverage edge into closed
subpaths of cubic Bézier segments. Every point of the traced pixel outline
SHALL lie within the tolerance plus one pixel of the resulting path, and the
tolerance SHALL be clamped to 0.5-10 px. A straight run of the outline SHALL
become a segment without handles, and an outline corner that turns by more
than 75° SHALL become a corner anchor. Each hole in the selection SHALL become
a subpath wound opposite to its outer boundary, so loading the path as a
selection with nonzero winding leaves the hole unselected. The fit is
approximate: CS6's algorithm is not published.

#### Scenario: A rectangle keeps four exact corners [mwp_rect]

- **WHEN** a selection of the rectangle (10, 20)-(60, 50) is traced at tolerance 2
- **THEN** the path is one closed subpath of four corner anchors at (10, 20), (60, 20), (60, 50) and (10, 50), with no handles

#### Scenario: A circle becomes a few smooth curves [mwp_curve]

- **WHEN** a selection of a disc of radius 40 is traced at tolerance 2
- **THEN** the path is one closed subpath of at most 16 anchors, at least one with handles, and every traced outline point lies within 3 px of the path

#### Scenario: A higher tolerance gives no more anchors [mwp_tolerance]

- **WHEN** the same disc selection is traced at tolerance 0.5 and at tolerance 10
- **THEN** the tolerance 10 path has no more anchors than the tolerance 0.5 path

#### Scenario: A hole stays open [mwp_hole]

- **WHEN** a ring selection (a disc of radius 40 minus a disc of radius 20) is traced and the path's nonzero coverage is taken
- **THEN** the path has two subpaths, the ring's pixels are covered and the centre pixel is not

### Requirement: Make Work Path command

The Paths panel's Make Work Path button SHALL be enabled only while the
document has a selection. Clicking it SHALL trace the selection with the last
tolerance used, 2 px by default. Alt-clicking it, or choosing Make Work Path…
from the panel menu, SHALL open the Make Work Path dialog with a Tolerance
field from 0.5 to 10 px holding the last tolerance; OK SHALL trace with the
entered value and remember it. The traced path SHALL replace the Work Path and
become the active row, and the selection SHALL be dropped, in one history
state named "Make Work Path". Undoing it SHALL restore the previous Work Path
and the selection. Without a selection the command SHALL do nothing and add
no history state.

#### Scenario: The button makes the Work Path [mwp_command]

- **WHEN** a rectangle selection exists and the Make Work Path button is clicked
- **THEN** the panel lists an active Work Path, the document has no selection, and the newest history state is "Make Work Path"

#### Scenario: Undo restores the selection and the old Work Path [mwp_undo]

- **WHEN** a Work Path exists, a selection is made, Make Work Path runs, and Undo is chosen
- **THEN** the previous Work Path and the selection are both back

#### Scenario: No selection, no command [mwp_no_selection]

- **WHEN** the document has no selection
- **THEN** the Make Work Path button is disabled and running the command returns false without a history state

#### Scenario: The dialog sets and remembers the tolerance [mwp_dialog]

- **WHEN** the Make Work Path dialog opens, Tolerance is set to 6.5, OK is pressed, and the dialog opens again
- **THEN** the dialog first showed 2.0, the Work Path was made, and the second dialog shows 6.5
