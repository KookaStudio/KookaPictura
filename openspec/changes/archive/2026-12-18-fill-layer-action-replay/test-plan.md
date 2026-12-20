# Fill layer action replay test plan

| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| `ae_fill_layer_record_replay` | Record an action, dispatch `layer.new.fill.solidColor` accepting the New Layer and color dialogs with a blue foreground, stop, then play the action on a new document | One `layer.new.fill.solidColor` step carries `kind: solid-color` and payload `2266cc`; playback creates a fill layer painting blue at the canvas corner | `tst_actions_default::solidFillRecordsAndReplays` |
| `ae_fill_layer_legacy` | Clear the recorded step's parameters, set a new foreground color, and play the action on a new document | Playback creates a solid fill layer with the current foreground color and finishes without error | `tst_actions_default::solidFillRecordsAndReplays` |
