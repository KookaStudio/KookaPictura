# tools/shape-path-operations Specification

## Purpose
The shape options bar's Path Operations menu and boolean combining of the new
outline with an existing shape or Work Path.

## Requirements

### Requirement: Path operation menu

The shape options bar SHALL offer New Layer, Combine Shapes, Subtract Front Shape, Intersect Shape Areas, and Exclude Overlapping Shapes in that order. Each operation SHALL have a distinct icon. The chosen operation SHALL persist in the shared shape options and be indicated in the menu. A separator SHALL precede the icon-led Merge Shape Components row, which is unavailable from the Shape tools.

#### Scenario: The menu lists the five operations

- **WHEN** a shape tool is active and the Path Operations menu opens
- **THEN** its enabled menu lists New Layer, Combine Shapes, Subtract Front Shape, Intersect Shape Areas, and Exclude Overlapping Shapes with distinct icons, indicates the current operation, and places the unavailable Merge Shape Components row below a separator

### Requirement: Shape-mode path operations

In Shape mode, a drawing operation SHALL append a separate editable component to the active eligible shape layer. Combine, Subtract Front Shape, Intersect Shape Areas, and Exclude Overlapping Shapes SHALL evaluate that component against the preceding coverage in path order. Combine with no active shape layer SHALL create a shape layer; Subtract, Intersect, and Exclude with no target SHALL change nothing. New Layer SHALL create a separate shape layer.

#### Scenario: An independently editable subtract component [editable_cutout]

- **WHEN** a user draws a subtracting rectangle inside a shape layer and moves only that rectangle
- **THEN** the former cutout fills and the new cutout appears, without changing the layer or underlying rectangle

#### Scenario: A valid operation can yield no coverage [editable_empty_result]

- **WHEN** a user intersects a shape with a disjoint component or subtracts a component that fully covers it
- **THEN** the layer has no fill, both components remain editable, and changing the operation can restore fill

#### Scenario: Subtract removes the overlap

- **WHEN** a rectangle shape layer is active, Subtract is chosen, and a second overlapping rectangle is drawn
- **THEN** the active layer's fill is the first rectangle minus the second and the overlap shows the layer below

#### Scenario: Intersect keeps the overlap

- **WHEN** a rectangle shape layer is active, Intersect is chosen, and a second overlapping rectangle is drawn
- **THEN** the active layer's fill is the intersection of the two rectangles

#### Scenario: Exclude removes the shared area

- **WHEN** a rectangle shape layer is active, Exclude is chosen, and a second overlapping rectangle is drawn
- **THEN** the shape covers both rectangles except their overlap

#### Scenario: Combine with no target creates a layer

- **WHEN** no shape layer is active and Combine is chosen while a rectangle is drawn
- **THEN** a new shape layer with the rectangle outline is created

### Requirement: Path-mode path operations

In Path mode, the drawing tool SHALL preserve the separately editable components when applying a path operation. New drawing SHALL use the active eligible path or the existing Work Path creation rules. Shape-tool Shift, Alt, and Shift+Alt at gesture start SHALL temporarily select Combine, Subtract, and Intersect, respectively.

#### Scenario: Subtract on the Work Path

- **WHEN** the Work Path holds a rectangle, Subtract is chosen, and a second overlapping rectangle is drawn in Path mode
- **THEN** the Work Path covers the difference of the two rectangles

#### Scenario: A saved path keeps coverage and its components [saved_path_operation]

- **WHEN** the user subtracts on an active saved path, saves and reopens the PSD, and makes a selection from the path
- **THEN** the editable contours remain separate and the selection omits the cutout

#### Scenario: Pen tools attach the chosen operation [pen_path_operation]

- **WHEN** the user chooses Subtract Front Shape with Pen or Freeform Pen and closes a path within an existing component
- **THEN** the new component retains Subtract and its interior drops out of path coverage

#### Scenario: Shape modifiers override the drawing operation [path_operation_modifiers]

- **WHEN** a user starts a Shape-tool Path-mode gesture with Shift, Alt, or Shift+Alt over an existing target
- **THEN** the new component uses Combine, Subtract, or Intersect, respectively, and the menu preference persists

### Requirement: Show the selected shapes while drawing

In Shape mode, shape tools SHALL show the outlines and anchors of selected eligible shapes when no explicit Paths target is active. Selection changes in the Layers panel SHALL refresh the outlines without editing the document.

#### Scenario: Shape tool layer selection [shape_tool_overlays]

- **WHEN** a user selects two visible shape layers with Rectangle active in Shape mode, then reduces the selection to one
- **THEN** the canvas shows both outlines while both are selected and drops the other outline when deselected, with no change to document history

### Requirement: Change and arrange existing path components

Path Selection SHALL apply a path operation to selected components on the active editable target. Path Arrangement SHALL reorder those components with their operations, evaluating from back to front.

#### Scenario: Changing the operation and order changes the fill [reorder_path_operation]

- **WHEN** a user changes an existing component to Subtract and moves it in front of a previously later additive component
- **THEN** the operation and order each change visible coverage and Undo restores the previous state

### Requirement: Resolve editable operations with explicit merge

Merge Shape Components SHALL resolve the ordered area of the active eligible path into regular geometry and record one undoable edit.

#### Scenario: Merge maintains coverage and can be undone [merge_editable_operations]

- **WHEN** a user invokes Merge Shape Components on a path with editable operations
- **THEN** coverage is preserved and Undo restores the original components and their operations
