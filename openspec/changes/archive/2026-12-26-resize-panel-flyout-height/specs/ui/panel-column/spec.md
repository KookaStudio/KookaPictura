## ADDED Requirements

### Requirement: Flyout bottom and corner resize

A rail or floating icon row flyout SHALL expose a vertical resize cursor along its bottom and a diagonal resize cursor at the lower canvas-facing corner. Resizing SHALL preserve the top and the edge nearest the rail, respect minimum dimensions and stay within the available screen or child host. Side drags SHALL change width alone. Reopening SHALL use the usual content-based size.

#### Scenario: Bottom drag [pc_flyout_bottom]
- **WHEN** the bottom edge is dragged vertically with horizontal movement
- **THEN** only the height changes and the top stays fixed

#### Scenario: Mirrored corner drag [pc_flyout_corner]
- **WHEN** a right rail flyout is dragged at bottom left or a left rail flyout at bottom right
- **THEN** both dimensions change with the opposite corner anchored

#### Scenario: Bounded floating row [pc_flyout_row_bounds]
- **WHEN** a floating icon row flyout is resized beyond its bounds or minimum
- **THEN** both axes stop at their respective limits and the original group returns on close
