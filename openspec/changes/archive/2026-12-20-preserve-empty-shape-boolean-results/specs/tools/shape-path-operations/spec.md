## ADDED Requirements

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
