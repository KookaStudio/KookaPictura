## MODIFIED Requirements

### Requirement: Vanishing Point workspace

The dialog SHALL have:

- a menu button with Show Edges (on, Ctrl+H) and Render Grids To Photoshop
  (off each session)
- Grid Size (1–1000) and Angle (0–360°, enabled only for a plane that may
  turn)
- a help line naming the tool's use, and OK / Cancel
- the tools, in CS6's order, Edit Plane (V), Create Plane (C), Marquee (M),
  Stamp (S), Brush (B), Transform (T), Eyedropper (I), Hand (H) and Zoom
  (Z), with a disabled Measure icon between Eyedropper and Hand
- options that follow the tool: Grid Size and Angle for the plane tools;
  Feather, Opacity, Heal and Move Mode for Marquee; Diameter, Hardness,
  Opacity, Heal and Aligned for Stamp; Diameter, Hardness, Opacity, Heal and
  Brush Color for Brush; Flip and Flop for Transform; Brush Color for
  Eyedropper
- the preview, with a zoom row and the title "Vanishing Point (name @
  zoom%)".

The rail SHALL separate plane tools, Marquee, painting tools, Transform,
the shared Eyedropper and Measure group, and navigation with five inset rules. The workspace SHALL use
the panel surface around the controls and the recessed surface around the image.
The lower left SHALL have minus and plus buttons, an editable percentage
and a menu with grouped zoom levels and named views. Preview capture SHALL
advance in bounded batches that yield for input between turns.

It SHALL open in Create Plane when the document has no planes and in Edit
Plane otherwise. Four Create Plane clicks SHALL make a plane and return to
Edit Plane; Backspace SHALL drop the last pending corner and Esc all of them.
Planes SHALL draw in their validity colour, with the active plane's nodes.

#### Scenario: The workspace opens with its controls [vp_controls]

- **WHEN** `tst_vanishing_point::opensWithControls` opens the dialog on a
  document with no planes
- **THEN** the title, the nine tools in order and a disabled Measure icon, Grid Size 100
  in 1–1000, Angle disabled, Show Edges on, Render Grids off and Create
  Plane selected are as stated

#### Scenario: Four clicks create a plane [vp_create]

- **WHEN** `tst_vanishing_point::fourClicksCreateAPlane` clicks three
  corners, presses Backspace, clicks two more, and separately presses Esc
  after two
- **THEN** one valid plane exists, Edit Plane is selected, and Esc left no
  pending corner

#### Scenario: Dragging reshapes and moves [vp_drag]

- **WHEN** `tst_vanishing_point::dragReshapesAndMoves` drags a corner and
  then the inside of a plane
- **THEN** the corner follows the pointer, and the move shifts every
  corner by the drag

#### Scenario: Ctrl-drag tears off and Angle turns [vp_tear_off_ui]

- **WHEN** `tst_vanishing_point::ctrlDragTearsOffAndAngleTurns` Ctrl-drags
  an edge node, sets Angle to 45, then selects the parent
- **THEN** a second plane is active with Angle enabled at 90, then 45; with
  the parent active Angle is disabled

#### Scenario: Ctrl-click cycles and Delete removes [vp_cycle_ui]

- **WHEN** `tst_vanishing_point::ctrlClickCyclesAndDeleteRemoves`
  Ctrl-clicks an overlap of two planes, then presses Delete
- **THEN** the active plane changes, and Delete removes it

#### Scenario: Show Edges hides the overlays [vp_show_edges]

- **WHEN** `tst_vanishing_point::showEdgesHidesOverlays` presses Ctrl+H
  twice
- **THEN** the canvas hides, then shows, the planes

#### Scenario: Undo and redo plane edits [vp_undo_ui]

- **WHEN** `tst_vanishing_point::undoRedoPlaneEdits` makes a plane and
  presses Ctrl+Z, then Ctrl+Shift+Z
- **THEN** the plane goes, then comes back

#### Scenario: Grid Size changes the grid [vp_grid_size]

- **WHEN** `tst_vanishing_point::gridSizeChangesTheGrid` sets Grid Size from
  100 to 50
- **THEN** the active plane draws more grid lines

#### Scenario: Tool shortcuts [vp_tool_keys]

- **WHEN** `tst_vanishing_point::toolShortcuts` presses C, M, S, B, T, I,
  H, Z, V
- **THEN** each selects its tool

#### Scenario: Edit and choose zoom [vp_zoom_controls]

- **WHEN** the user types a percentage or selects a preset or named view
- **THEN** the view, field and title reflect the zoom, Actual Pixels sets 100%, Fit in View caps at 100%, and Fit on Screen may enlarge

#### Scenario: Large previews advance in batches [vp_preview_batches]

- **WHEN** a megapixel preview is requested
- **THEN** bounded capture work advances across responsive turns without a fixed frame delay per copy unit and presents the correct image
