## ADDED Requirements

### Requirement: Independent dock divider ownership

Each full-height divider SHALL show one horizontal resize cursor and resize only the column on its window-edge side. The document SHALL absorb the opposite delta. Inner columns SHALL translate without changing width, label visibility or the alignment of open rail flyouts. Outer columns SHALL stay in place.

#### Scenario: Outer and inner divider arithmetic [dock_width_delta]

- **WHEN** a dock with widths 280, 42 and 320 from canvas outward grows one column by 100, 48 or 80 respectively within its permitted range
- **THEN** the selected width becomes 380, 90 or 400 respectively and only the canvas loses that amount of space

#### Scenario: Consistent hit ownership [dock_width_hit]

- **WHEN** each divider is dragged at Color and Properties heights on either side
- **THEN** its cursor and owner remain the same and it tracks the pointer until the width limits are reached

#### Scenario: Rail moves with its flyout [dock_width_anchor]

- **WHEN** an outer column grows beside an iconic rail with an open flyout
- **THEN** the rail keeps its width and labels and its flyout stays at the rail edge

### Requirement: Preferred dock widths survive layout changes

Each column SHALL retain its chosen normal width and a docked rail SHALL save its chosen strip width separately. Window resizing SHALL use canvas space first, respect minimum widths and restore preferred widths as space becomes available. Temporary layout constraints SHALL NOT change saved widths.

#### Scenario: Recover from limited space [dock_width_restore]

- **WHEN** the window shrinks below the preferred layout, the workspace is saved and restored and the window grows again
- **THEN** normal columns and the rail regain their chosen widths and expanding the rail restores its separate normal width

#### Scenario: Scale an iconic dock [dock_width_scale]

- **WHEN** UI size changes with a collapsed or manually widened rail and the workspace is saved and restored
- **THEN** the strip and its separate expanded width SHALL scale proportionally and the rail SHALL retain its label visibility
