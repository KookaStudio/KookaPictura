## ADDED Requirements

### Requirement: Distinct gradient adjustment artwork

The Adjustments panel SHALL show Gradient Map as a wide, continuous horizontal
ramp and Gradient fill as a square ramp under their existing logical IDs.

#### Scenario: Gradient controls remain distinguishable [adjustment_gradient_ramps]
- **WHEN** the app renders `adjustments.gradient-map` and `adjustments.gradient` at 16 logical pixels at 1× and 2×
- **THEN** the map has a wider than tall frame with smoothly increasing tint opacity across its interior and the fill keeps its square silhouette
