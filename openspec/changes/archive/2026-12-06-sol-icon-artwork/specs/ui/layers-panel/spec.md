## ADDED Requirements

### Requirement: Shape filter in the layer kind bar

The Layer Kind filter bar SHALL offer Shape with the `layers.kindShape`
icon in place of its Background kind button. Shape rows SHALL match the
Shape criterion. Adjustment rows SHALL continue to match the Adjustment
criterion, independently of Shape.

#### Scenario: Shape and Adjustment are separate kinds [sol_shape_filter]

- **WHEN** a document contains a shape and a regular adjustment layer and
  the Shape kind button is selected
- **THEN** the shape remains visible and the adjustment is filtered out
