## ADDED Requirements

### Requirement: Smart Filter mask stroke presents dirty regions

An exact Smart Filter mask stroke SHALL share its brush coverage tiles for live presentation and retain the original mask storage until commit. Region compositing SHALL limit Smart Filter mask preparation to the requested area and reuse a warm filter-chain result when only coverage changes.

#### Scenario: An exact mask stroke is painted and cancelled [sfa_live_stroke_shares_coverage]

- **WHEN** an exact stroke paints a Smart Filter mask in successive regions and is cancelled
- **THEN** the live mask shares the stroke coverage tiles and cancellation restores the original mask and canvas without a history entry

#### Scenario: A region is redrawn after filter mask changes [sfa_region_mask_mix]

- **WHEN** a region is redrawn after edits to the Smart Filter mask
- **THEN** only intersecting source pixels are prepared for the region and its output matches the corresponding portion of a full render
