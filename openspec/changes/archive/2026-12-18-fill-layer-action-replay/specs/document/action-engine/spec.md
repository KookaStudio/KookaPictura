## ADDED Requirements

### Requirement: Fill layer creation records and replays

The system SHALL record the confirmed options of a fill layer created through
`Layer > New Fill Layer > Solid Color…`, `Gradient…`, or `Pattern…` as one
command step carrying the kind, content payload, name, color label, blend mode,
opacity, and clipping. Playback SHALL create the fill layer with those recorded
values. A persisted step with empty parameters SHALL still replay using the
current foreground color for Solid Color, the default gradient for Gradient, and
the first available pattern for Pattern. A cancelled fill dialog SHALL append no
step.

#### Scenario: Solid Color fill records and replays [ae_fill_layer_record_replay]

- **WHEN** recording is active and the user confirms Solid Color fill with a color, then plays the action on a new document
- **THEN** one `layer.new.fill.solidColor` step carries `kind: solid-color` and the color payload, and playback creates the same colored fill layer

#### Scenario: Legacy empty fill step still replays [ae_fill_layer_legacy]

- **WHEN** an existing `layer.new.fill.solidColor` step has no recorded parameters and is played
- **THEN** playback creates a solid fill layer with the current foreground color instead of failing
