# imaging/adaptive-wide-angle-constraint-editing Specification

## Purpose
Adaptive Wide Angle's constraint rotation handles, the Save/Load Constraints
fly-out and its file, and the Detail view drawing the constraints.

## Requirements

### Requirement: Constraint rotation handles

A selected line constraint SHALL show two rotation handles on its output
chord, at a quarter and three quarters of its length. Dragging one SHALL
turn the constraint about the chord's middle and fix it at the dragged angle,
drawn green, with the circle it turns on and the line drawn green while
dragging. Holding `S` during the drag SHALL snap it to Horizontal or
Vertical, whichever the angle is nearer. Polygons SHALL have no rotation
handles.

#### Scenario: The snap picks the nearer axis [awa_rotate_snap_rule]

- **WHEN** `pictura-app::rotation_fixes_and_snaps` turns a line to 30°
  without snapping, then snaps 30°, 60° and 170°
- **THEN** the first is Fixed at 30°, then Horizontal, Vertical and
  Horizontal

#### Scenario: Dragging a handle fixes the angle [awa_rotate_handles]

- **WHEN** `tst_adaptive_wide_angle::rotationHandleFixesTheAngle` selects a
  line constraint and drags its second rotation handle a quarter turn
- **THEN** the constraint is fixed (green) and its output chord's angle is
  within 2° of the drag's

#### Scenario: S-drag snaps to an axis [awa_rotate_snap]

- **WHEN** `tst_adaptive_wide_angle::sDragSnapsToAxis` holds `S` and drags a
  rotation handle to a near-vertical angle
- **THEN** the constraint is Vertical (magenta)

### Requirement: Save and Load Constraints

The workspace SHALL offer a fly-out menu with `Save Constraints…` and
`Load Constraints…`. Saving SHALL write the constraints as a Pictura text
file (header `# Pictura Adaptive Wide Angle constraints 1`, then one
`line <orientation> x0 y0 x1 y1` or `polygon x0 y0 …` per constraint, points
as layer fractions, orientation `unfixed`, `horizontal`, `vertical` or
`fixed <radians>`). Loading SHALL replace the constraints with the file's;
a file without the header, with a malformed line or a point outside 0–1
SHALL be refused whole and leave the constraints unchanged. Both items
SHALL use the application's file dialogs (the built-in dialog on a native
install, the portal in a sandbox) offering the `.pwac` filter first, and
Save SHALL add `.pwac` to a name without a suffix.

#### Scenario: The file round-trips [awa_constraint_file]

- **WHEN** `pictura-filters::constraint_file_round_trips` writes a set with
  each orientation and a polygon and parses it back
- **THEN** the parsed set equals the written one

#### Scenario: A malformed file is refused [awa_constraint_file_refused]

- **WHEN** `pictura-filters::constraint_file_refuses_malformed` parses text
  without the header, with an unknown word, with an odd coordinate count, and
  with a point past 1
- **THEN** each is refused

#### Scenario: Save then Load restores the set [awa_save_load]

- **WHEN** `tst_adaptive_wide_angle::saveAndLoadConstraints` draws a
  Horizontal line and a polygon, saves, deletes both, loads the file, then
  loads a malformed file
- **THEN** the fly-out offers both items, the load restores two constraints
  with their states, and the malformed load leaves them unchanged

#### Scenario: The fly-out uses the app's file dialogs [awa_save_load_dialogs]

- **WHEN** `tst_adaptive_wide_angle::flyoutUsesTheAppFileDialogs` answers
  the application's save dialog with a name without a suffix, removes the
  constraint, and answers the open dialog with the saved file
- **THEN** both dialogs offer the `.pwac` filter first, the file is written
  with `.pwac` added, and the load restores the constraint

### Requirement: Detail view constraints

With Show Constraints on, the Detail view SHALL draw the constraints over its
picture in their state colours; with it off, SHALL not.

#### Scenario: The Detail view draws the constraints [awa_detail_constraints]

- **WHEN** `tst_adaptive_wide_angle::detailDrawsConstraints` hovers over an
  unfixed constraint with Show Constraints on, then off
- **THEN** the Detail picture holds cyan pixels the first time and none the
  second
