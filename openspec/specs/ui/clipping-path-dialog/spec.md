# ui/clipping-path-dialog Specification

## Purpose
Designates a saved path as the document's clipping path, with its output
flatness, through the Paths panel menu's Clipping Path dialog.

## Requirements

### Requirement: Clipping Path designation

The Paths panel menu's Clipping Path… dialog SHALL list None and every saved
path, preselecting the current designation, and SHALL offer a Flatness field
that is blank (the output device's default) or a value from 0.2 to 100 device
pixels. OK SHALL designate the chosen saved path with the flatness, or clear
the designation for None, as one history state named "Clipping Path"; an
unchanged choice SHALL add no state. A flatness outside 0.2-100 SHALL be
refused and leave the dialog open. The designated path's row SHALL show its
name in bold. Renaming the designated path SHALL keep it designated, and
deleting it SHALL clear the designation. The Work Path SHALL NOT be a choice.

#### Scenario: Designating a saved path [clip_designate]

- **WHEN** a saved path "Outline" exists, Clipping Path… is chosen, "Outline" is picked with Flatness 8 and OK is pressed
- **THEN** "Outline" is the clipping path with flatness 8, its row is bold, the newest history state is "Clipping Path", and Undo clears the designation

#### Scenario: Flatness range [clip_flatness_range]

- **WHEN** Flatness 0.1 is entered and OK is pressed, then the field is cleared and OK is pressed
- **THEN** the first OK is refused with the dialog still open, and the second designates the path with a blank flatness

#### Scenario: Rename keeps it, delete clears it [clip_rename_delete]

- **WHEN** the designated path is renamed to "Cutout" and then deleted
- **THEN** after the rename "Cutout" is designated, and after the delete nothing is

#### Scenario: Disabled without saved paths [clip_disabled]

- **WHEN** the document has only a Work Path
- **THEN** Clipping Path… is disabled in the Paths panel menu
