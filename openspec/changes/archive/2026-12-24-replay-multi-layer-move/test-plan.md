# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `ae_move_multi_replay` | Three layers; select two; record a Move drag; undo; select the third; play. | Both recorded layers move by the offset and are selected; the third stays; one history state. | `tst_actions_tools::multiLayerMoveReplays` |
| `ae_move_multi_duplicate_replay` | As above with Alt held. | Two copies at the offset; originals in place. | `tst_actions_tools::multiLayerDuplicateReplays` |
| `ae_move_single_path_replay` | Record a step with `layerPath` alone; select two layers; play. | Only the anchor layer moves. | `tst_actions_tools::singlePathMoveStepReplays` |
| `ae_move_missing_layer` | Record a two-layer drag; play it on a one-layer document. | Playback reports an error; the layer and the history are unchanged. | `tst_actions_tools::multiLayerMoveNeedsEveryLayer` |
