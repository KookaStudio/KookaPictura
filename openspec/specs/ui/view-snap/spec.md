# ui/view-snap Specification

## Purpose
View > Snap and View > Snap To: the application-wide switch and targets that
make selections, crops, slices, shapes, paths, moves, transforms, guides and
the ruler origin land on shown guides, grid lines, slice edges, layer edges and
document bounds (#305).

## Requirements

### Requirement: Snap and Snap To commands

`View > Snap` (`Shift+Ctrl+;`) SHALL be a checkable command that turns snapping
on or off. `View > Snap To` SHALL hold the checkable targets Guides, Grid,
Layers, Slices and Document Bounds, followed by All, which checks all five, and
None, which clears all five; All and None SHALL NOT change `View > Snap`. Snap
and every target SHALL default to on, as in CS6, and their state SHALL be
application-wide and persist across restarts in the session store. Every Snap
and Snap To command SHALL require an open document. `View > Show > Smart Guides`
SHALL carry no default shortcut.

#### Scenario: CS6 defaults [snap_defaults]

- **WHEN** the application starts with no stored session and a document is open
- **THEN** View > Snap and the five Snap To targets are checkable and checked, and `Shift+Ctrl+;` is bound to View > Snap and to no other command

#### Scenario: All and None [snap_to_all_none]

- **WHEN** Snap To > None runs, then Snap To > Grid, then Snap To > All
- **THEN** after None all five targets are cleared with View > Snap still checked, after Grid only Grid is checked, and after All all five are checked

#### Scenario: The state persists [snap_persists]

- **WHEN** View > Snap is turned off and Snap To > Slices is cleared, and the session is saved and loaded again
- **THEN** the loaded session has Snap off, Slices cleared and the other four targets on

#### Scenario: No document [snap_needs_document]

- **WHEN** no document is open
- **THEN** View > Snap and every Snap To command are disabled

### Requirement: Snap targets

While View > Snap is on, a dragged point or edge SHALL land on an enabled
target when it is within 8 screen pixels of it, measured separately on each
axis at the view's zoom (including the pixel aspect ratio's horizontal scale).
The targets SHALL be: shown guides (Guides); the shown grid's lines and
subdivision lines (Grid); the edges of the shown user slices (Slices); the content
bounds of visible layers that have content, excluding the layers being dragged
(Layers); and the document's edges (Document Bounds). A target that is enabled
but not shown SHALL NOT attract. Of the targets within reach on an axis, the
nearest SHALL win; equally near targets SHALL be preferred in the order Guides,
Grid, Slices, Layers, Document Bounds. With View > Snap off, or with every
target cleared, nothing SHALL snap. When a moving box snaps, the edge closest
to a target on each axis SHALL decide that axis's offset. The CS6 snap distance
and precedence are undocumented; this rule is an approximation.

#### Scenario: A point snaps to a guide [snap_guide]

- **WHEN** guides are shown with a vertical guide at 40 and a point at (36, 10) snaps at 100% zoom
- **THEN** the point lands at (40, 10)

#### Scenario: Grid subdivisions attract [snap_grid_subdivision]

- **WHEN** the grid is shown every 40 pixels with 4 subdivisions and a point at (21, 29) snaps at 100% zoom
- **THEN** the point lands at (20, 30)

#### Scenario: A hidden target does not attract [snap_hidden_target]

- **WHEN** Snap To > Grid is on, the grid is hidden, and a point at (21, 29) snaps at 100% zoom
- **THEN** the point is unchanged

#### Scenario: Snap off [snap_off]

- **WHEN** View > Snap is off, guides are shown with a vertical guide at 40, and a point at (38, 10) snaps
- **THEN** the point is unchanged

#### Scenario: The distance follows the zoom [snap_zoom_distance]

- **WHEN** a vertical guide is shown at 40 and the view is at 200% zoom
- **THEN** a point at x = 37 lands on 40 and a point at x = 35 is unchanged

#### Scenario: Equal distances prefer guides [snap_tie_order]

- **WHEN** a guide at 40 and a document edge at 44 are both enabled and a point at x = 42 snaps
- **THEN** the point lands on the guide at 40

#### Scenario: Layer and document edges [snap_layer_bounds]

- **WHEN** a visible layer's content spans x 50 to 90 in a 200-pixel-wide document and points at x = 53, 87 and 196 snap
- **THEN** they land at 50, 90 and 200

#### Scenario: A box snaps by its nearest edge [snap_box_offset]

- **WHEN** a 30-pixel-wide box whose left edge starts at 10 is dragged 25 pixels right with a vertical guide at 64
- **THEN** its right edge lands on the guide, so the applied offset is 24

### Requirement: Tools that snap

While View > Snap applies, the following drags SHALL snap to the targets:
the Rectangular and Elliptical Marquee's press and drag points; the Crop
tool's drawn box, dragged edges and corners, and a Classic-mode box move; the
Slice tool's drawn slice; a Slice Select move or resize, excluding the edited
slice from the targets; the shape tools' press and drag points; the Pen tool's
placed anchors; Path Selection and Direct Selection moves of components or
anchors, by the moved set's bounds; the Move tool's moved layer content, by its
bounds; a selection or selected-content move, by the selection's bounds; and a
Free Transform drag of a corner or side handle, by the handle's position, or of
the whole box, by its bounds. The Crop tool SHALL snap only through these
targets, with no snapping of its own. A rotation SHALL NOT snap. With View >
Snap off, none of these drags SHALL snap.

#### Scenario: Marquee [snap_marquee]

- **WHEN** a vertical guide is shown at 40 and a rectangular marquee is dragged from (15, 15) to (37, 30)
- **THEN** the selection is the rectangle from (15, 15) to (40, 30)

#### Scenario: Marquee with Snap off [snap_marquee_off]

- **WHEN** View > Snap is off, a vertical guide is shown at 40, and a rectangular marquee is dragged from (15, 15) to (37, 30)
- **THEN** the selection is the rectangle from (15, 15) to (37, 30)

#### Scenario: Crop [snap_crop]

- **WHEN** a horizontal guide is shown at 50 and a crop box is drawn from (10, 10) to (60, 47)
- **THEN** the pending crop's bottom edge is at 50

#### Scenario: Crop with Snap off [snap_crop_off]

- **WHEN** View > Snap is off and a crop box is drawn from (10, 10) to (60, 197) in a 200-pixel-tall document
- **THEN** the pending crop's bottom edge is at 197

#### Scenario: Slice [snap_slice]

- **WHEN** a vertical guide is shown at 40 and a slice is drawn from (15, 15) to (37, 30)
- **THEN** the new user slice spans x 15 to 40

#### Scenario: Slice Select [snap_slice_select]

- **WHEN** a user slice spanning x 10 to 30 is moved 27 pixels right with Slice Select and a vertical guide is shown at 60
- **THEN** the slice's right edge lands on the guide, so the slice spans x 40 to 60

#### Scenario: Shape [snap_shape]

- **WHEN** a vertical guide is shown at 40 and a rectangle shape is drawn from (15, 15) to (37, 30)
- **THEN** the shape's path spans x 15 to 40

#### Scenario: Pen anchor [snap_pen]

- **WHEN** a vertical guide is shown at 40 and the Pen tool clicks at (37, 20)
- **THEN** the path's new anchor is at (40, 20)

#### Scenario: Path component [snap_path_component]

- **WHEN** a path component whose left edge is at 10 is dragged 27 pixels right with Path Selection and a vertical guide is shown at 40
- **THEN** the component's left edge is at 40

#### Scenario: Move tool [snap_move_layer]

- **WHEN** Smart Guides are hidden, a layer whose content's left edge is at 60 is dragged 17 pixels left with the Move tool, and a vertical guide is shown at 40
- **THEN** the layer's content left edge is at 40

#### Scenario: Selection move [snap_selection_move]

- **WHEN** a selection whose left edge is at 10 is dragged 27 pixels right with the Rectangular Marquee and a vertical guide is shown at 40
- **THEN** the selection's left edge is at 40

#### Scenario: Transform handle [snap_transform_handle]

- **WHEN** a Free Transform's right side handle at x 60 is dragged to x 77 and a vertical guide is shown at 80
- **THEN** the box's right edge is at 80

#### Scenario: Transform move [snap_transform_move]

- **WHEN** a Free Transform box whose left edge is at 20 is dragged 17 pixels right from inside and a vertical guide is shown at 40
- **THEN** the box's left edge is at 40

### Requirement: Smart Guides follow Snap

While View > Snap is off, Smart Guides SHALL NOT pull moving content; they
SHALL still draw a guide where an edge or centre is already exactly aligned.
While View > Snap is on, a Smart Guide and a Snap To target SHALL compete on
each axis, and the one needing the smaller adjustment SHALL win; the losing
axis's Smart Guide lines SHALL not be drawn.

#### Scenario: Snap off stops the pull [smart_guides_snap_off]

- **WHEN** View > Snap is off and a layer is dragged with the Move tool to two pixels short of the document centre
- **THEN** the layer lands where the pointer put it and no Smart Guide is drawn

#### Scenario: The nearer target wins [smart_guides_compete]

- **WHEN** View > Snap is on, a layer's centre is dragged to 3 pixels short of the document centre while its left edge is 1 pixel short of a shown vertical guide
- **THEN** the layer's left edge lands on the guide and no vertical Smart Guide is drawn
