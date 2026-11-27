# tools/path-selection-tool Specification

## Purpose
The Path Selection tool: select and move whole paths and path components.

## Requirements

### Requirement: Path Selection tool

Clicking a Work Path component (its outline, a lone anchor, or the inside of a
closed one) SHALL select it whole, drawing its anchors solid, without recording
history; clicking empty canvas SHALL clear the selection. Dragging a component
SHALL move it, handles included, and record exactly one "Drag Path" state;
Alt-dragging SHALL leave it in place and move a copy, recording one "Duplicate
Path Component" state. Delete or Backspace SHALL remove a selected component as
one "Delete Path" state. Show Bounding Box SHALL frame the selected component's
curve.

#### Scenario: Select, move, copy, and delete a component

- **WHEN** the `tst_path_selection_tools` test clicks inside a closed square beside an open line, drags it, toggles Show Bounding Box, Alt-drags it, and presses Delete
- **THEN** the click records nothing, the drag records one "Drag Path" state moving only the square, the bounding box frames its curve, the Alt-drag adds a moved copy as one "Duplicate Path Component" state, and Delete removes the copy as one "Delete Path" state

### Requirement: Select path components and anchors

Path Selection and Direct Selection SHALL support Shift-click toggling and marquee selection of multiple components or anchors respectively, including across components of the active Work, saved, or editable shape/vector-mask path. An ordinary click SHALL replace the relevant selection. Clicking empty canvas, switching tools, changing the path target, or invalidating selection through document changes SHALL clear it. Selected components and anchors SHALL be visually distinguishable. Selection alone SHALL NOT edit geometry or add history.

#### Scenario: Toggle and replace selection [pt_select]

- **WHEN** components or anchors in different components are selected by Shift-click and then an ordinary click selects another
- **THEN** Shift-click toggles the hit item, the ordinary click replaces the selection, and geometry and history remain unchanged

#### Scenario: Marquee selection [pt_marquee]

- **WHEN** a marquee encloses items in multiple components of the active path
- **THEN** the enclosed components or anchors are selected and visibly distinguished without changing geometry or history

#### Scenario: Clear and invalidate selection [pt_clear]

- **WHEN** multiple items are selected and the user clicks empty canvas, switches tools, changes the target, or a document change invalidates the selection
- **THEN** selection clears without adding history, including when the replacement target has matching indices

### Requirement: Merge Shape Components

Path Selection SHALL expose Merge Shape Components in its Path Operations menu. The command SHALL normalize overlapping components of the active editable path as one undoable edit. It SHALL compare the effective input and output fills on a shared i64 overlay grid and decline when component or hole counts, edge contacts, or bidirectionally certified boundary displacement differ beyond 1/256 document pixel. Overlay quantization and floating-point predicates limit detection of sub-grid topology changes. Work and saved paths SHALL use the 0.1-pixel adaptive flattening and recursion cap used by path coverage; layer vector masks SHALL use the renderer's closed polylines. It SHALL preserve independent contours and other document paths. An explicitly selected Paths row SHALL take priority over shape-layer fallback. It SHALL use the target's effective fill rule and preserve layer styling and mask flags. Unavailable, unchanged, or unsupported input SHALL leave document geometry and history, including redo, intact.

#### Scenario: Merge overlapping active Work Path contours [merge_work]

- **WHEN** a Work Path contains overlapping additive contours, an existing hole, and an independent curve, and the user chooses Merge Shape Components
- **THEN** the overlap is resolved into one outer contour, the hole and independent curve remain, and one Undo restores the original contours

#### Scenario: Merge nested overlapping contours [merge_nested]

- **WHEN** overlapping contours are enclosed by another contour that contributes to the target's winding or parity
- **THEN** the result preserves the original filled and unfilled regions, including the overlap, within the stated boundary tolerance

#### Scenario: Merge a saved path or a layer vector outline [merge_target]

- **WHEN** the user merges a selected saved path while a shape layer is selected, and then merges an eligible layer vector outline
- **THEN** each merge only changes its own target, the layer uses its own fill rule, and style and mask flags are retained

#### Scenario: Merge a curved layer mask [merge_curved_mask]

- **WHEN** overlapping curved contours in an eligible layer vector mask are merged
- **THEN** the result preserves the renderer's effective filled region within the stated boundary tolerance and retains any open mask contours unchanged

#### Scenario: Merge with a focused contour [merge_focus]

- **WHEN** one contour of the active path has focus and the path contains another overlapping group
- **THEN** the command merges the whole active path, including that other group, without changing another path

#### Scenario: No geometry to merge [merge_noop]

- **WHEN** the user has no editable target or tries to merge unchanged or unsupported geometry
- **THEN** no new history state or geometry change is produced and any redo branch remains available

#### Scenario: Decline an unsafe layer mask rewrite [merge_mask_declined]

- **WHEN** an imported mask has stored operations that cannot safely survive a rewrite, or normalization would remove its last filled contour and make the mask permissive
- **THEN** the mask bytes, effective fill and history, including any redo branch, remain unchanged
