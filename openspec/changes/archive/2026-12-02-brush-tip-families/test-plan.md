# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `btf_define` | Author a tip from known RGBA and feathered selection, also with a raster mask on the layer; accept the name in the UI | Same correct coverage and dimensions with or without the mask; one library entry and no document mutation | `pictura-app::define_brush_keeps_feather_and_ignores_layer_mask`, `tst_extended_brush_tips::defineBrushRegistersPreset` |
| `btf_define_refuse` | Cancel the name prompt and check a selection whose width is over 2500 | Both leave the brush library unchanged | `tst_extended_brush_tips::invalidOrCancelledDefineDoesNotAddPreset` |
| `btf_sample_controls` | Apply an authored sampled preset, resize it, and invoke Use Sample Size from the picker and Brush panel | Original size restored and hardness editing disabled | `tst_extended_brush_tips::sampleSizeAndHardnessFollowTheTip` |
| `btf_sample_persist` | Save and read an asymmetric brush preset, then stamp it | Actual dark, partly covered, and empty pixels reflect the stored sample | `pictura-app::authored_brush_roundtrips_and_stamps` |
| `btf_erodible_raster` | Stamp identical paths with soft and firm versions, then compare fresh and worn dabs | Softer tip wears faster and its footprint changes | `pictura-paint::erodible_wear_advances_with_contact` |
| `btf_erodible_ui` | Draw with an erodible brush and reset it with Sharpen Tip | Wear changes the live preview across strokes and sharpening restores it | `tst_extended_brush_tips::erodiblePreviewFollowsWearAndSharpen` |
| `btf_erodible_cancel` | Draw with erodible until wear changes, then cancel | Preview and history return to their opening values | `tst_extended_brush_tips::cancelledStrokeRestoresTipWear` |
| `btf_spray_raster` | Compare seeded spray at low and high pressure and with changed droplet size and amount | Pressure and controls affect shape and repeat input renders exactly | `pictura-paint::spray_is_deterministic_and_pressure_sensitive` |
| `btf_spray_ui` | Select spray and change spatter amount with build-up off | Preview changes and separate build-up option remains off | `tst_extended_brush_tips::sprayControlsDoNotEnableBuildUp` |
| `btf_actions` | Try to record each procedural tip with Actions tool recording enabled | Recorder refuses before adding a replay step | `pictura-app::procedural_brush_tips_are_not_recorded_as_round` |
