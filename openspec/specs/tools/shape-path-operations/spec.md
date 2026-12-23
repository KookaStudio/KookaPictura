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

### Requirement: Commit an empty Boolean outline

When a Shape tool's Boolean operation produces no area on an editable shape layer with an enabled, non-inverted, full-density mask, the application SHALL keep the shape layer and commit an explicit-empty outline in one undoable Path Operation. It SHALL preserve the layer appearance settings and any unrelated Work Path. A subsequent Combine on that editable empty shape SHALL reuse the same layer.

When a Shape tool in Path mode produces an empty result on the active Work Path or saved path, the application SHALL clear that path's geometry in one undoable Path Operation. An empty named path SHALL keep its name and row. An empty result without an applicable target SHALL leave geometry and history unchanged.

#### Scenario: Shape Boolean removes all area [shape_boolean_empty]

- **WHEN** a Rectangle tool operation intersects disjoint rectangles, subtracts a covering rectangle, or excludes an identical rectangle on an eligible shape layer
- **THEN** the same layer shows no filled area, its existing appearance settings and unrelated Work Path remain, Undo restores the original outline, Redo clears it, and Combine can refill the same layer

#### Scenario: Shape Boolean has no target [shape_boolean_no_target]

- **WHEN** Subtract, Intersect, or Exclude is used in Shape mode with no shape layer active
- **THEN** no layer, geometry, or history is added

#### Scenario: Path Boolean removes all area [path_boolean_empty]

- **WHEN** an Intersect of disjoint rectangles in Path mode targets the Work Path or a named saved path
- **THEN** only the active path geometry is cleared in one Undo step, and an empty named path remains in the Paths panel under its existing name
