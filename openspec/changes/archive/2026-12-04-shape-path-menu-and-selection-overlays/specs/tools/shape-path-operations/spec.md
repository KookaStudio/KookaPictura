## MODIFIED Requirements

### Requirement: Path operation menu

The shape options bar SHALL offer New Layer, Combine Shapes, Subtract Front Shape, Intersect Shape Areas, and Exclude Overlapping Shapes in that order. Each operation SHALL have a distinct icon. The chosen operation SHALL persist in the shared shape options and be indicated in the menu. A separator SHALL precede the icon-led Merge Shape Components row, which is unavailable from the Shape tools.

#### Scenario: The menu lists the five operations

- **WHEN** a shape tool is active and the Path Operations menu opens
- **THEN** its enabled menu lists New Layer, Combine Shapes, Subtract Front Shape, Intersect Shape Areas, and Exclude Overlapping Shapes with distinct icons, indicates the current operation, and places the unavailable Merge Shape Components row below a separator

## ADDED Requirements

### Requirement: Show the selected shapes while drawing

In Shape mode, shape tools SHALL show the outlines and anchors of selected eligible shapes when no explicit Paths target is active. Selection changes in the Layers panel SHALL refresh the outlines without editing the document.

#### Scenario: Shape tool layer selection [shape_tool_overlays]

- **WHEN** a user selects two visible shape layers with Rectangle active in Shape mode, then reduces the selection to one
- **THEN** the canvas shows both outlines while both are selected and drops the other outline when deselected, with no change to document history
