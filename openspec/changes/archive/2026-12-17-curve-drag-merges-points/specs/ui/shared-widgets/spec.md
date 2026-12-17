## ADDED Requirements

### Requirement: Curve point merging under a drag

When the user drags a `CurveWidget` control point with the mouse, any
non-endpoint control point whose input the drag reaches or crosses SHALL be
removed, and the dragged point SHALL stay selected at the drag position. This
SHALL hold both with and without the Curves secondary controls. Endpoints SHALL
never be removed this way. A drag toward an endpoint SHALL keep the existing
clamp. Moving the selected point through `moveSelected` (numeric entry, arrow
keys, the on-image tool) SHALL keep the strict clamp between neighbours and
SHALL NOT remove points.

#### Scenario: A dragged point absorbs its neighbour [sw_curve_merge]

- **WHEN** a Curves editor has points at inputs 0, 100, 130, 255 and the user drags the point at 130 left to input 100
- **THEN** the curve has three points, 0, 100 and 255, and the dragged point is selected at input 100 with the dragged output

#### Scenario: A fast drag absorbs every crossed point [sw_curve_merge_many]

- **WHEN** the user drags a point past two neighbouring interior points in a single move
- **THEN** both crossed points are removed and the dragged point remains

#### Scenario: Contour and HDR editors merge too [sw_curve_merge_plain]

- **WHEN** a curve editor without the Curves secondary controls has points at 0, 100, 130, 255 and the user drags the point at 130 onto input 100
- **THEN** the curve has three points and the dragged point is at input 100

#### Scenario: Endpoints survive and numeric moves clamp [sw_curve_merge_guard]

- **WHEN** the user drags an interior point onto the white endpoint, or calls `moveSelected` with an input equal to a neighbour's
- **THEN** no point is removed and the moved point stops one level short of its neighbour
