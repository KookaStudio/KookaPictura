## ADDED Requirements

### Requirement: Viewport-first Raw development
The Raw and filter previews SHALL select detail from the visible physical viewport, retain valid sharp coverage during replacement and preserve sampling alignment.

#### Scenario: Bounded visible work [raw_viewport_work]
- **WHEN** the user zooms into a large file at a device scale greater than one
- **THEN** eligible development is bounded to visible source tiles at physical display resolution plus sampling margins

#### Scenario: Tile alignment [raw_tile_seams]
- **WHEN** a nonuniform source crosses tile boundaries or the last partial tile
- **THEN** tile samples match a single development at the same origin and level

#### Scenario: Pan reuse [raw_pan_reuse]
- **WHEN** the visible rectangle shifts within or across a tile
- **THEN** overlapping valid tiles are reused and only missing cells are scheduled

#### Scenario: Sharp retention [raw_sharp_edit]
- **WHEN** settings change at zoom while a complete view exists
- **THEN** sharp pixels remain visible until replacement, and provisional thumbnails only fill gaps

#### Scenario: Comparison and fallback [raw_tile_fallback]
- **WHEN** a source requires nonlocal processing or a comparison view is active
- **THEN** a correctness-preserving fallback supplies complete detail when needed and comparison panes keep independent sampling origins
