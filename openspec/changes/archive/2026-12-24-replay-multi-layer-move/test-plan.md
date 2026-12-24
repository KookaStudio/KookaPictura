# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `ae_move_multi_replay` | Three layers; select two; record a Move drag; undo; select the third; play. | Both recorded layers move by the offset and are selected; the third stays; one history state. | `tst_actions_tools::multiLayerMoveReplays` |
| `ae_move_multi_duplicate_replay` | As above with Alt held. | Two copies at the offset; originals in place. | `tst_actions_tools::multiLayerDuplicateReplays` |
| `ae_move_single_path_replay` | Record a step with `layerPath` alone; select two layers; play. | Only the anchor layer moves. | `tst_actions_tools::singlePathMoveStepReplays` |
| `ae_move_missing_layer` | Record a step for layers 1 and 2; select layer 0 of a two-layer document; play. | Playback reports an error; the layers, the history, and the selection are unchanged. | `tst_actions_tools::multiLayerMoveNeedsEveryLayer` |
| `ae_move_multi_mask_target` | Record a two-layer drag; undo; target the anchor's unlinked mask; play. | Both layers move. | `tst_actions_tools::multiLayerMoveIgnoresTheMaskTarget` |
| `ae_move_mask_drag` | Select two layers with the anchor's unlinked mask targeted; record a drag. | The step has the anchor and no layer list. | `tst_actions_tools::maskDragRecordsOnlyItsLayer` |
| `ae_move_step_label` | Record a two-layer drag; read the step's layer row. | `layerPaths: 0, 1`. | `tst_actions_tools::multiLayerMoveStepListsItsLayers` |
