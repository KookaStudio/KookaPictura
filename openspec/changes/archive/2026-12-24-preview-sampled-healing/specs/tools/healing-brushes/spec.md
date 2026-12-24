## ADDED Requirements

### Requirement: Sampled Healing Brush feedback

A sampled Healing Brush gesture SHALL show a temporary repair on the canvas while painting. Cancellation SHALL discard that repair and release SHALL commit the complete stroke as one history state. Distant source points SHALL preserve the sampled result.

#### Scenario: Sampled stroke previews before release [heal_live]

- **WHEN** a user samples texture and presses and moves the brush on a plain area
- **THEN** a repair appears before release, history stays unchanged until release and tool switching discards the preview

#### Scenario: Distant donor preserves repair [heal_distant]

- **WHEN** a user samples a distant area within the active RGB layer
- **THEN** the committed repair matches the equivalent contiguous-window solve
