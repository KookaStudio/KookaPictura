# Spec Delta

## ADDED Requirements

### Requirement: Floating document windows stay below the panel overlays

A floating document window SHALL stay below the application's floating panel
overlays while it remains above the application frame. Raising or activating a
floating document window SHALL NOT put it above a floating panel overlay.

#### Scenario: A document float stays below the floating panels [dtw_float_below_panels]

- **WHEN** the Tools column floats and a document window is floated and
  activated
- **THEN** the floating document window stays below the floating Tools overlay
