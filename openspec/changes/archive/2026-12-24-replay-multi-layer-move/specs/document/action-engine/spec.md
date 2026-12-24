# Spec Delta

## ADDED Requirements

### Requirement: Move steps cover every selected layer

A recorded Move drag (`tool.move`) SHALL carry the paths of all layers that were
selected at the press, and the anchor layer. Playback SHALL select those layers
and SHALL move them, or duplicate them and move the copies, in one history
state. When the document lacks one of the recorded layers, the step SHALL fail
and SHALL NOT move any layer. A step that carries only the anchor layer SHALL
replay on that layer alone.

#### Scenario: A multi-layer move replays on every layer [ae_move_multi_replay]

- **WHEN** a Move drag of two selected layers is recorded, undone, and the action is played with another layer selected
- **THEN** both layers move by the recorded offset in one history state, both are selected, and no other layer moves

#### Scenario: A multi-layer Alt-drag replays as duplicates [ae_move_multi_duplicate_replay]

- **WHEN** an Alt-drag of two selected layers is recorded, undone, and the action is played
- **THEN** both layers are duplicated, the copies sit at the recorded offset, and the originals stay in place

#### Scenario: A step with the anchor alone replays on one layer [ae_move_single_path_replay]

- **WHEN** a step that carries only the anchor layer is played while several layers are selected
- **THEN** only the anchor layer moves

#### Scenario: A missing layer fails the step [ae_move_missing_layer]

- **WHEN** a multi-layer step is played on a document that lacks one of the recorded layers
- **THEN** playback stops with an error and the document is unchanged
