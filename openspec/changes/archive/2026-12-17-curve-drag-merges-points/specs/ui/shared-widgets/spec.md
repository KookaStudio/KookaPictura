## ADDED Requirements

### Requirement: Curve point merging under a drag

When the user drags a `CurveWidget` control point with the mouse so that the
cursor overlaps the square of a neighbouring non-endpoint control point (within
6 px on both axes), that neighbour SHALL be removed and the dragged point SHALL
stay selected at the drag position. Removal SHALL repeat within the same move
while the next neighbour is also overlapped. A point with another point between
it and the dragged point SHALL NOT be removed. A drag that passes a neighbour's
input without overlapping it SHALL NOT remove it; the existing clamp SHALL
apply.
This SHALL hold both with and without the Curves secondary controls. Endpoints SHALL never
be removed this way. Moving the selected point through `moveSelected` (numeric
entry, arrow keys, the on-image tool) SHALL keep the strict clamp between
neighbours and SHALL NOT remove points.

#### Scenario: A point dropped over its neighbour merges [sw_curve_merge]

- **WHEN** a Curves editor has points at inputs 0, 100, 130, 255 and the user drags the point at 130 over the point at (100, 100)
- **THEN** the curve has three points and the dragged point is selected at the drag position

#### Scenario: A drag past a point leaves it in place [sw_curve_merge_many]

- **WHEN** the user drags a point horizontally past a neighbour's input far below it, then back
- **THEN** no point is removed and the dragged point ends where it was released

#### Scenario: A point beyond a neighbour is shielded [sw_curve_merge_reach]

- **WHEN** a Curves editor has points at 0, 100, 150, 200, 255 and the user drags the point at 100 so the cursor lands over the point at 200
- **THEN** no point is removed and the dragged point clamps to input 149

#### Scenario: Stacked neighbours merge in one move [sw_curve_merge_stack]

- **WHEN** the cursor in a single move overlaps two adjacent points at inputs 100 and 101
- **THEN** both are removed and the dragged point is selected at the drag position

#### Scenario: Contour and HDR editors merge too [sw_curve_merge_plain]

- **WHEN** a curve editor without the Curves secondary controls has points at 0, 100, 130, 255 and the user drags the point at 130 over the point at (100, 100)
- **THEN** the curve has three points and the dragged point is at input 100

#### Scenario: Endpoints survive and numeric moves clamp [sw_curve_merge_guard]

- **WHEN** the user drags an interior point over the white endpoint, or calls `moveSelected` with an input equal to a neighbour's
- **THEN** no point is removed and the moved point stops one level short of its neighbour
