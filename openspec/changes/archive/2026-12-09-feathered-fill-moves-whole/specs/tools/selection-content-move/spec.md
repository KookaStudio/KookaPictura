## MODIFIED Requirements

### Requirement: Move selected pixels
When a selection is active, the Move tool SHALL drag the selected pixels rather
than the whole layer: the covered pixels are cleared from the source layer and
re-created at the dragged offset inside that same layer, and the selection mask
moves with them by the same offset. With no active selection, the Move tool
SHALL continue to move the whole layer. When the active target cannot take a
content move — a type or shape layer, a hidden target, or a layer whose
position, pixel, or cut-transparency lock refuses it — the Move tool SHALL move
the whole layer instead, except that a position lock SHALL refuse the press
before any preview or history state. The preflight SHALL agree with the engine's
refusals, so a content move the engine would refuse never moves the selection
outline first. When the selection reaches every pixel the active pixel layer
shows on the canvas (every pixel with alpha above zero has selection coverage
above zero) and covers at least one of them only in part, as after filling a
feathered selection, a drag that does not
duplicate SHALL move the whole layer, previewed live, and SHALL translate the
selection by the same offset in the same history state, so no fringe of the
layer is left behind. A selection tool's Ctrl drag SHALL move such a layer whole
in the same way. This rule is approximated from captures of CS6; Adobe's rule is
not published.

#### Scenario: Drag moves the selected pixels
- **WHEN** a selection is active and the Move tool is dragged by `(dx, dy)`
- **THEN** the selected pixels appear offset by `(dx, dy)`, the source area is cleared, and the layer count is unchanged

#### Scenario: The selection follows the pixels
- **WHEN** the Move tool commits a selected-pixel drag by `(dx, dy)`
- **THEN** the active selection mask is translated by `(dx, dy)`

#### Scenario: No selection still moves the layer
- **WHEN** no selection is active and the Move tool is dragged
- **THEN** the whole layer moves, as before

#### Scenario: A type layer moves as a whole under a selection [scm_type_whole]
- **WHEN** a selection is active over a type layer and the Move tool drags it
- **THEN** the whole type layer moves with the drag, the selection stays, and one `Move Layer` state is recorded

#### Scenario: A position-locked target refuses cleanly [scm_locked_clean]
- **WHEN** a selection is active over a position-locked layer and the Move tool is pressed and dragged
- **THEN** no preview starts, the layer's pixels and rect are unchanged, and no history state is added

#### Scenario: A feathered fill moves whole with its selection [scm_feather_fill_whole]
- **WHEN** a layer was filled through a feathered selection that is still active and the Move tool drags inside it
- **THEN** the whole layer previews and moves, its fringe outside the selection included, nothing is left at the old place, the selection moves by the same offset, one `Move Layer` state is recorded, and one undo restores the layer and the selection

#### Scenario: A Ctrl drag moves the feathered fill whole [scm_feather_fill_ctrl]
- **WHEN** the same fill is dragged inside the selection with a selection tool and Ctrl held
- **THEN** the whole layer and the selection move by the drag offset in one `Move Selection` state, with nothing left at the old place

#### Scenario: Reach is decided per shown pixel on the canvas [scm_reach_rule]
- **WHEN** the selection is checked against the active layer
- **THEN** any coverage above zero reaches a pixel, one shown pixel without coverage keeps the selected-pixel cut, a selection covering every shown pixel fully keeps the cut (it takes the same pixels), pixels off the canvas are not checked, and a layer that shows no pixel on the canvas is not reached
