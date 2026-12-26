# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| clone_restore | Sample, restore a snapshot, revert, then replace the document | Local strokes work through both restores and stop after replacement | `tst_stamp_hold::cloneRestoredDocument` |
| clone_all | Sample a donor with multiple or no selected layers, switch sample scopes | Layer scopes refuse with source guidance and the composite paints and previews | `pictura-paint::sampling_scopes_drop_layers_above_and_optionally_adjustments`, `tst_stamp_hold::cloneCompositeDonor`, `tst_clone_source_overlay::crossDocumentHealingPreview` |
| Numeric suffix sizing | Toggle the suffix before and after enlarging the font | Editor respects the minimum hint and shrinks by the text advance | `tst_smoke::numericFieldStepsAndSuffix` |
| Grouped controls at narrow size | Enlarge the font at minimum dock width | Controls stay visible and meet minimum hints | `tst_clone_source_overlay::narrowPanelLayout` |
