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

In Shape mode, a non-zero path operation SHALL combine the newly drawn outline
with the active shape layer's outline and replace that layer's outline in one
"Path Operation" state. Combine with no active shape layer SHALL create a new
shape layer; Subtract, Intersect, and Exclude with no target SHALL change
nothing. New Shape SHALL keep the existing new-layer behaviour.

#### Scenario: Subtract removes the overlap

- **WHEN** a rectangle shape layer is active, Subtract is chosen, and a second rectangle overlapping it is drawn
- **THEN** the active layer's outline is the first rectangle minus the second and the overlap shows the layer below

#### Scenario: Intersect keeps the overlap

- **WHEN** a rectangle shape layer is active, Intersect is chosen, and a second overlapping rectangle is drawn
- **THEN** the active layer's outline is the intersection of the two rectangles

#### Scenario: Exclude removes the shared area

- **WHEN** a rectangle shape layer is active, Exclude is chosen, and a second overlapping rectangle is drawn
- **THEN** the active layer's outline covers both rectangles except their overlap

#### Scenario: Combine with no target creates a layer

- **WHEN** no shape layer is active and Combine is chosen while a rectangle is drawn
- **THEN** a new shape layer with the rectangle outline is created

### Requirement: Path-mode path operations

In Path mode, a non-zero path operation SHALL combine the newly drawn outline
with the Work Path and replace it in one "Path Operation" state.

#### Scenario: Subtract on the Work Path

- **WHEN** the Work Path holds a rectangle, Subtract is chosen, and a second overlapping rectangle is drawn in Path mode
- **THEN** the Work Path becomes the difference of the two rectangles

### Requirement: Show the selected shapes while drawing

In Shape mode, shape tools SHALL show the outlines and anchors of selected eligible shapes when no explicit Paths target is active. Selection changes in the Layers panel SHALL refresh the outlines without editing the document.

#### Scenario: Shape tool layer selection [shape_tool_overlays]

- **WHEN** a user selects two visible shape layers with Rectangle active in Shape mode, then reduces the selection to one
- **THEN** the canvas shows both outlines while both are selected and drops the other outline when deselected, with no change to document history
