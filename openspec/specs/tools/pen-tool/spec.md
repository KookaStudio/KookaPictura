# tools/pen-tool Specification

## Purpose
The Pen tool: place and edit Bezier anchors on the Work Path, close or resume
subpaths, and auto add/delete anchors.

## Requirements

### Requirement: Pen tool

A Pen click SHALL add a corner anchor to the Work Path and a press-and-drag
SHALL add a smooth anchor whose handles mirror the drag through the anchor;
Shift SHALL snap the new anchor (or handle) to 45°. Clicking the first anchor
of the subpath being drawn SHALL close it; Enter, Esc, Ctrl-click, or switching
tools SHALL end it open, and clicking an open endpoint SHALL resume drawing from
it. With Auto Add/Delete on and nothing being drawn, a click on a segment SHALL
add an anchor and a click on an anchor SHALL delete it. Each placed anchor SHALL
record exactly one history state, and undo SHALL restore the previous path.

#### Scenario: Drawing and closing a path

- **WHEN** the `tst_pen_tools` Pen test clicks twice, drags once, and clicks the first anchor
- **THEN** one "New Work Path", two "Add Anchor Point", and one "Close Path" state are recorded, the dragged anchor is smooth with mirrored handles, and the subpath is closed

#### Scenario: Auto Add/Delete

- **WHEN** the `tst_pen_tools` test clicks a closed path's segment and then the new anchor with the Pen
- **THEN** one "Add Anchor Point" and one "Delete Anchor Point" state are recorded; with Auto Add/Delete off the same click starts a new subpath

### Requirement: Paths panel lists the Work Path

Once the Work Path has an anchor, the Paths panel SHALL list it as one row
named "Work Path" in italics, selected, with a thumbnail of the path on the
canvas; with no Work Path it SHALL show "No Paths". The panel SHALL follow
edits, undo, and redo of the path.

#### Scenario: The first anchor creates the row

- **WHEN** the `tst_pen_tools` panel test places a Pen anchor, then undoes every anchor
- **THEN** the panel lists one selected, italic "Work Path" row with a thumbnail, and after the undo it lists none

### Requirement: Pen Enter waits for an unfocused value input

The Pen tool's Enter path finish SHALL run only when no keyboard-editable value
input has focus. While a value input has focus, Enter SHALL belong to the input
(see `ui/value-input-enter`); Esc, Ctrl-click, and switching tools SHALL still
end the subpath regardless of focus.

#### Scenario: A focused value field keeps the path open [pen_path_enter_field_focus]

- **WHEN** a subpath is being drawn, a value input has focus, and Enter is
  pressed
- **THEN** the field commits and the subpath stays open; a later Enter with no
  value input focused ends it open

### Requirement: Pen output modes

The Pen and Freeform Pen options bar SHALL offer Mode: Shape, Path, or Pixels,
defaulting to Shape. Shape and Pixels SHALL land when a drawing session ends —
by closing the path, Enter, Esc, Ctrl-click, a Freeform release, or switching
tools. Shape SHALL create a new shape layer from the drawn components and clear
the Work Path; Pixels SHALL stroke the path onto the active pixel layer with the
current brush and foreground colour. Path SHALL save the drawn path as the next
`Path <n>` saved path when it is closed or explicitly finished (Enter, Esc,
Ctrl-click, or a Freeform release) and leave the Work Path in place; switching
tools only ends the session. The Add, Delete, and Convert anchor tools SHALL NOT
change the output mode or land a path.

#### Scenario: The mode control is present and shared [pen_output_mode_bar]

- **WHEN** the `tst_pen_tools` mode test selects the Pen and then the Freeform Pen
- **THEN** both options bars show Shape, Path, and Pixels with Shape selected, and changing one page's mode changes the other's

#### Scenario: Shape mode creates a shape layer [pen_output_shape]

- **WHEN** the `tst_pen_tools` shape test closes a Pen square with Mode Shape
- **THEN** one shape layer is added, the Work Path is empty, the layer shows the foreground fill inside the square, and one "Pen Tool" state is recorded

#### Scenario: Path mode saves the path [pen_output_path]

- **WHEN** the `tst_pen_tools` path test closes a Pen square with Mode Path
- **THEN** a saved path named "Path 1" is added, and the Work Path still holds the four closed anchors

#### Scenario: Pixels mode strokes the layer [pen_output_pixels]

- **WHEN** the `tst_pen_tools` pixels test closes a Pen square with Mode Pixels
- **THEN** no layer is added, the square's edge is painted with the foreground colour, and one "Stroke Path" state is recorded

### Requirement: Pen drawing Options bar follows the output and target

Pen and Freeform Pen SHALL present the existing Shape, Path, and Pixels modes. Shape mode SHALL provide functional fill and stroke appearance for publishing a shape and for a single eligible shape layer. Linked width and height SHALL edit an existing eligible shape. Path and Pixels SHALL retain their geometry and brush behavior, respectively. Geometry-only targets SHALL NOT receive shape appearance. Shape publication SHALL be one creation edit including appearance and applicable straight-edge snapping. Failed publication SHALL preserve the pre-publication Work Path, layer stack, document resources, active target, history and redo. Freeform Shape SHALL stage its geometry without an intermediate history entry; Pen SHALL retain its existing anchor and close-path history, and Pixels and Path landing SHALL retain their existing behavior. Pen and Freeform Pen SHALL retain their tool-specific gesture options.

#### Scenario: Draw and then edit a Pen shape [pen_draw_shape_options]

- **WHEN** a user configures appearance and straight-edge snapping in Pen Shape mode, draws a closed contour, and changes appearance and linked bounds on the selected shape
- **THEN** the shape uses the configured appearance and snapped geometry on creation, and the layer property changes are undoable

#### Scenario: Draw a Freeform Pen shape then change output mode [freeform_draw_shape_options]

- **WHEN** a user configures Freeform Pen appearance, draws a shape, and changes to Path or Pixels
- **THEN** the new shape has the configured style, the other modes keep their existing outputs, and shape appearance controls are unavailable for geometry-only or raster outputs

#### Scenario: Reject invalid pattern publication [pen_publish_failure]

- **WHEN** a Pen or Freeform Shape publication cannot load its configured fill or stroke pattern
- **THEN** no partial layer or resource is retained, the pre-publication Work Path and active target remain, and history and redo are unchanged

#### Scenario: Publish a styled Magnetic shape [magnetic_shape_options]

- **WHEN** a user configures appearance and straight-edge snapping and completes a Magnetic Pen Shape trace
- **THEN** the resulting layer has that appearance and snapped geometry in one undoable and redoable publication, while explicit saved and vector-mask rows remain geometry targets

### Requirement: Pen gives access to component commands

When a completed path or shape target is available, the Pen drawing Options pages SHALL offer access to Merge Shape Components and to the selection tool for component alignment and distribution. Their Path Operations menu SHALL list, in order, New Layer, Combine Shapes, Subtract Front Shape, Intersect Shape Areas, Exclude Overlapping Shapes, a separator, and Merge Shape Components, with New Layer checked when the shared shape path operation is New Layer; selecting an operation SHALL persist in the shared shape options and Pen Shape mode SHALL apply the chosen boolean to the active shape layer. Merge Shape Components SHALL be enabled only for an applicable completed target with at least two components. The handoff SHALL retain the intended geometry target and SHALL be unavailable while a pointer gesture, open Pen subpath, active Magnetic trace or conflicting live session exists. The document and exact target SHALL be captured before Pen deactivation and revalidated after the tool switch; a changed document or target SHALL prevent command dispatch.

#### Scenario: Pen Shape options offer the full Path Operations menu [pen_shape_path_operations]

- **WHEN** a user opens the Pen Shape options Path Operations menu before and after targeting overlapping shape geometry, selects Subtract Front Shape, and draws a second contour overlapping the active shape layer
- **THEN** the menu lists New Layer (checked), Combine Shapes, Subtract Front Shape, Intersect Shape Areas, Exclude Overlapping Shapes, a separator, and Merge Shape Components; Subtract removes the overlap in one "Path Operation" state, and Merge is disabled without a two-component target and enabled with one

#### Scenario: Hand completed geometry to Path Selection [pen_component_handoff]

- **WHEN** a user invokes the Pen toolbar component commands while targeting completed geometry
- **THEN** the selected path or shape reaches Path Selection, Merge uses its existing admission and undo, and alignment and distribution operate on components selected there

#### Scenario: Refuse an unfinished or retargeted handoff [pen_handoff_idle]

- **WHEN** a pointer gesture, open Pen subpath, Magnetic trace or conflicting session is active, or the document or exact target changes during tool switching
- **THEN** the component command does not dispatch against a different target and existing geometry and history are preserved

### Requirement: Pen shape booleans commit eligible targets and empty results

Pen shape booleans SHALL recheck the active shape's write eligibility at
commit. Refused publication SHALL preserve the target and pre-publication Work
Path. A valid empty result SHALL replace its target geometry in one undoable
Path Operation and render no shape after PSD save and reopen. A subsequent
Combine on that empty shape SHALL be able to populate its outline.

#### Scenario: Refuse a protected shape [pen_protected_shape_boolean]

- **WHEN** a Pen shape boolean targets a position-locked or fully locked shape
- **THEN** the shape geometry, layer count and closed Work Path are preserved
  without a Path Operation history entry

#### Scenario: Commit an empty shape [pen_empty_shape_boolean]

- **WHEN** a Pen shape boolean intersects disjoint contours or subtracts a
  contour covering the target
- **THEN** it commits once, clears the staged Work Path and leaves a shape
  with no rendered pixels that supports undo, redo, save and reopen, and Combine

#### Scenario: Preserve legacy permissive masks [pen_legacy_empty_mask]

- **WHEN** the vector mask decoder reads an empty mask with no initial-fill record
- **THEN** the renderer keeps the existing permissive coverage
