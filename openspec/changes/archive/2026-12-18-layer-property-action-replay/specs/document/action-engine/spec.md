## ADDED Requirements

### Requirement: Layer property edits record and replay

The system SHALL record Layers-panel property edits as command steps while
recording is active: blend mode (`layer.blend.mode`), opacity (`layer.opacity`),
fill (`layer.fill`), visibility (`layer.visibility`), rename (`layer.rename`),
color label (`layer.colorLabel`), and lock (`layer.lock`). Playback SHALL apply
the recorded values to the selected or active layer. Layer link/unlink, move
up/down, arrange front/forward/backward/back, and delete hidden layers SHALL
also replay from their recorded steps.

#### Scenario: Layer properties record and replay [ae_layer_properties_record_replay]

- **WHEN** recording is active and the user changes a layer's blend mode, opacity, fill, lock, visibility, and name in the Layers panel, then plays the action on a new document
- **THEN** each edit appends one step with its value and playback restores the same blend mode, opacity, fill, lock, visibility, and name

### Requirement: Adjustment layer creation records and replays

The system SHALL record adjustment-layer creation from the Adjustments panel,
Layers panel menu, and Layer > New Adjustment Layer menu with the kind and
confirmed New Layer options. Playback SHALL create an adjustment layer of the
same kind with those options.

#### Scenario: Adjustment layer records and replays [ae_adjustment_layer_record_replay]

- **WHEN** recording is active and the user creates an Invert adjustment layer from the Layers panel, then plays the action on a new document
- **THEN** one `layer.new.adjustment` step records `kind: invert` and playback creates the Invert adjustment layer
