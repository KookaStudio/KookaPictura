# Layer property action replay test plan

| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| `ae_layer_properties_record_replay` | Record an action while changing blend mode to Hard Light, opacity to 50%, fill to 25%, locking all, hiding, and renaming the layer via the Layers panel; stop; play on a new document | Six steps record in order (`layer.blend.mode`, `layer.opacity`, `layer.fill`, `layer.lock`, `layer.visibility`, `layer.rename`) with their values; playback restores Hard Light, 50% opacity, 25% fill, locked, hidden, and the new name | `tst_actions_default::layerPropertiesRecordAndReplay` |
| `ae_adjustment_layer_record_replay` | Record an action while creating an Invert adjustment layer, stop, then play on a new document | One `layer.new.adjustment` step carries `kind: invert`; playback creates the adjustment layer and inverts the white canvas to black | `tst_actions_default::adjustmentLayerRecordsAndReplays` |
