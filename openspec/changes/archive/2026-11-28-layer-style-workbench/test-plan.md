| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| style-repeat-edit | Add an overlay, edit and reorder across the original, hide and show via the footer, then delete instances including the original. | Values, pixels and row state follow each instance and other types remain unaffected. | `tst_layer_style::repeatedEffectsAndOrdering` |
| style-repeat-save | Add and independently edit repeats of each of the five families; save and reopen PSD and PSB and inspect the compatibility composite. | Ordered effects and parameters reopen in Pictura and the composite includes their appearance. | `pictura-render::repeated_effects_survive_psd_and_psb` |
| style-repeat-opaque | Open and cancel a legacy-only style and an opaque multi-effect style. | Repeat authoring is visibly unavailable and the original bytes survive. | `pictura-render::repeat_refuses_opaque_and_legacy_styles`, `tst_layers_row_menu::repeatAuthoringRefusesOpaqueStyles` |
| style-repeat-paths | Exercise scale, global light, bounds, cached recompositing, rasterization and Create Layers with repeats. | Each applicable instance participates and materialized appearance agrees. | `pictura-render::repeated_effects_participate_in_render_paths` |
| style-staged-preview | Edit with Preview off, toggle it on, commit, undo and cancel a later edit. | Preview, history and opening state follow the contract. | `tst_layer_style::previewStagesStyleEdits` |
| style-preset-save | Save a staged repeated style and load the named preset. | Configured instances and parameters are restored. | `tst_layer_style::stylePresetKeepsInstances` |
| style-bevel-texture | Toggle texture, compare shading and round-trip the settings. | Enabled relief changes shading and its controls are retained. | `pictura-render::bevel_texture_round_trips_and_renders`, `tst_layer_style::bevelSubpages` |
| Opening on an effect and cancelling | Open Color Overlay, edit opacity and cancel with Preview on. | The preview changes and cancellation restores the opening style. | `tst_layer_style::dialogOpensOnItsEffectAndCancelDropsTheEdits` |
| Pattern Overlay picks a built-in pattern | Open Pattern Overlay and choose the second pattern. | The row, menu and canvas reflect the selection. | `tst_layer_style::patternOverlayPicksABuiltInPattern` |
| OK records one state | Edit Stroke and accept, then accept an idle dialog. | One history state is added for the edit and none for the idle visit. | `tst_layer_style::okRecordsOneState` |
| dialog-contour-editor | Edit a bevel contour and cancel with Preview on. | The shading changes then returns, with no history entry. | `tst_layer_style::contourPresetChangesTheBevelAndCancelDropsIt`, `tst_layer_style::bevelSubpages` |
| dialog-gloss-contour | Set and accept a bent gloss contour. | The stored points and rendered shading change. | `tst_layer_style::glossContourWritesTheEffect` |
| dialog-contour-gate | Disable Contour. | Subcontrols disable and the effect renders without the contour. | `tst_layer_style::contourCheckboxGatesTheSubControls`, `tst_layer_style::bevelSubpages` |
| dialog-gradient-editor | Edit and accept a three-stop gradient with Preview on. | The swatch, stored stops and canvas update. | `tst_layer_style::gradientEditorWritesTheOverlayStops` |
| dialog-gradient-cancel | Change gradient stops and cancel the nested editor. | The original gradient remains. | `tst_layer_style::gradientEditorCancelKeepsTheGradient` |
| dialog-gradient-strict | Drag gradient stops to the same location. | Locations remain strictly increasing. | `tst_layer_style::gradientEditorKeepsLocationsStrict` |
| dialog-gradient-simple | Open the gradient editor. | Solid mode is available and Noise and Smoothness are unavailable. | `tst_layer_style::gradientEditorHidesNoiseAndSmoothness` |
| dialog-gradient-opaque | Accept a transparent preset. | Stops and swatch become opaque. | `tst_layer_style::gradientEditorPresetStaysOpaque` |
| dialog-channel-include | Disable an RGB channel and cancel with Preview on. | Composite changes and returns without a history entry. | `tst_layer_style::channelIncludeChangesTheCompositeAndCancelRestores` |
| dialog-channel-modes | Open blending options in RGB, grayscale and CMYK. | Only RGB shows the three channel controls. | `tst_layer_style::channelRowFollowsTheDocumentMode` |
| Values and order | Open blending options with mixed flag values. | Controls show each value in order. | `tst_layer_style::advancedBlendingFlags`, `pictura-render::advanced_blending_flag_values` |
| Live edit and cancel | Toggle each flag with Preview on using suitable effects and masks; cancel. | Canvas and flag change and then restore. | `tst_layer_style::advancedBlendingPreview` |
| Accept and undo | Change flags, accept, reopen and undo. | One history entry records the changes and undo restores them. | `tst_layer_style::advancedBlendingFlags` |
| Save and reopen | Change flags, save and reopen PSD and PSB. | Dialog displays the saved values. | `tst_layer_style::advancedBlendingRoundTrip` |
