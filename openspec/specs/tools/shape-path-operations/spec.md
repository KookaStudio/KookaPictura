# tools/shape-path-operations Specification

## Purpose
The shape options bar's Path Operations menu and boolean combining of the new
outline with an existing shape or Work Path.

## Requirements

### Requirement: Path operation menu

The shape options bar SHALL offer Path Operations with, in order, New Layer,
Combine Shapes, Subtract Front Shape, Intersect Shape Areas, Exclude Overlapping
Shapes, a separator, and Merge Shape Components. New Layer SHALL be checked
when the shared shape option's path operation is New Layer. Each operation
choice SHALL persist in the shared shape options. Merge Shape Components SHALL
be disabled unless an editable geometry target with at least two components is
available; choosing it SHALL normalize overlapping components of the active
shape or path target as one undoable edit.

#### Scenario: The menu lists the full CS6 operations

- **WHEN** a shape tool is active
- **THEN** its Path Operations menu is enabled and lists New Layer (checked), Combine Shapes, Subtract Front Shape, Intersect Shape Areas, Exclude Overlapping Shapes, a separator, and Merge Shape Components, and selecting an operation checks it and persists in the shared shape options

#### Scenario: Merge shape layer components from the menu

- **WHEN** a shape tool targets an active shape layer with overlapping components and the user chooses Merge Shape Components
- **THEN** the menu item is enabled, the merge records one "Merge Shape Components" state, and the layer has one component; without a multi-component editable target the item is disabled

### Requirement: Shape-mode path operations

In Shape mode, a non-zero path operation SHALL combine the newly drawn outline
with the active shape layer's outline and replace that layer's outline in one
"Path Operation" state. Combine with no active shape layer SHALL create a new
shape layer; Subtract, Intersect, and Exclude with no target SHALL change
nothing. New Layer SHALL keep the existing new-layer behaviour.

#### Scenario: Subtract removes the overlap

- **WHEN** a rectangle shape layer is active, Subtract Front Shape is chosen, and a second rectangle overlapping it is drawn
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

- **WHEN** the Work Path holds a rectangle, Subtract Front Shape is chosen, and a second overlapping rectangle is drawn in Path mode
- **THEN** the Work Path becomes the difference of the two rectangles
