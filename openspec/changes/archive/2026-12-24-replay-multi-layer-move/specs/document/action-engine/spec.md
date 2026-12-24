# Spec Delta

## ADDED Requirements

### Requirement: Move steps cover every selected layer

A recorded Move drag (`tool.move`) of several selected layers SHALL carry the
paths of all layers that were selected at the press, and the anchor layer; a drag
that moves only the anchor layer or its unlinked mask SHALL carry the anchor
alone. Playback SHALL select the recorded layers and SHALL move them, or
duplicate them and move the copies, in one history state, even while a layer
mask is the edit target. When the document lacks one of the recorded layers, the
step SHALL fail and SHALL leave the document and the layer selection unchanged.
A step that carries only the anchor layer SHALL replay on that layer alone.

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
- **THEN** playback stops with an error, and the document and the selected layers are unchanged

#### Scenario: A mask edit target does not take the move [ae_move_multi_mask_target]

- **WHEN** a multi-layer step is played while the anchor layer's unlinked mask is the edit target
- **THEN** every recorded layer moves

#### Scenario: A mask drag records its layer alone [ae_move_mask_drag]

- **WHEN** an unlinked mask is dragged with the Move tool while several layers are selected
- **THEN** the step carries the anchor layer and no list of layers

#### Scenario: The panel lists the layers of a step [ae_move_step_label]

- **WHEN** a multi-layer Move step is expanded in the Actions panel
- **THEN** its layers are shown as a comma-separated list
