# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `psf_blend_round_trip` | Set a preserved and a typed-only Smart Filter to Multiply at 40%, write, re-read; check unknown entry and blendOptions keys | Blend mode and opacity survive, and unknown keys survive the edit | `pictura-codec::blend_options_round_trip_and_edit` |
| `psf_blend_defaults` | Read entries with no blendOptions and with an unknown mode or wrong opacity type | Normal and 100% are used | `pictura-codec::blend_options_default_when_missing_or_unknown` |
| `psf_blend_replace_keeps` | Re-attach and in-place replace an entry carrying Multiply at 40% | The typed and preserved blend options stay Multiply/40% | `pictura-codec::replace_keeps_position_flag_and_blend_options`, `pictura-codec::reattach_over_a_preserved_filter_keeps_unmodeled_keys` |
| `psf_blend_bake_refuses` | Bake a preserved entry with unknown mode or wrong opacity type | Baking refuses and no channels are returned | `pictura-codec::can_bake_refuses_malformed_blend_options`, `pictura-render::bake_refuses_malformed_preserved_blend_options` |
| `sfb_render` | Render a chain at Normal/100%, opacity 0, and Multiply at 50% over opaque and translucent pixels | Normal/100% is the filter output, opacity 0 is the input, and Multiply/50% matches Fade semantics | `pictura-render::blend_mode_and_opacity_shape_the_chain` |
| `sfb_bake` | Bake a source preview through a Multiply/50% Smart Filter | The baked pixels equal the chain render | `pictura-render::bake_applies_blend_options` |
| `sfb_cache` | Composite a filtered Smart Object, change its typed opacity, composite again | The second composite reflects the new opacity | `pictura-render::typed_blend_change_invalidates_chain_cache` |
| `sfcm_filter_menu` | Right-click a filter row | The four items in order; Edit Smart Filter Blending Options… is enabled | `tst_layers_smart_filters::smartFilterRowMenu` |
| `sfcm_edit_gate` | Right-click a camera-raw and an unmodeled filter | Edit Smart Filter… enabled, then disabled | `tst_layers_smart_filters::editSmartFilterIsGatedOnKind` |
| `sfcm_edit` | Edit Smart Filter… on Lens Correction | Its dialog opens prefilled | `tst_layers_smart_filters::editSmartFilterRequestsTheDialog` |
| `sfcm_double_click` | Double-click a generic filter row | Its dialog opens prefilled | `tst_smart_filter_apply::doubleClickReopensTheFilterDialog` |
| `sfcm_filter_actions` | Disable then Delete a filter | Disabled, then removed | `tst_layers_smart_filters::filterRowDisablesAndDeletes` |
| `sfbd_open_prefill` | Set Multiply at 40%, open Edit Smart Filter Blending Options… | Mode, opacity, and Preview show the stored values | `tst_layers_smart_filters::blendingOptionsDialogOpensPrefilled` |
| `sfbd_mode_gating` | Open the dialog on a Lab document; check the engine's allowed table | Restricted modes are disabled in the combo and refused by the bridge | `tst_layers_smart_filters::blendingOptionsGateModes`, `pictura-app::blending_mode_gating_follows_document` |
| `sfbd_preview_cancel` | Change opacity with Preview on, toggle Preview off and on, Cancel | The canvas previews without history, Preview off restores, Cancel restores the original image and values | `tst_layers_smart_filters::blendingOptionsPreviewAndCancel`, `pictura-app::preview_and_cancel_restore_blending` |
| `sfbd_commit_undo` | Set Multiply at 40% and OK; then Undo; then open and OK unchanged | One `Smart Filter Blending Options` state, undo restores values and pixels, unchanged OK records none | `tst_layers_smart_filters::blendingOptionsCommitAndUndo`, `pictura-app::apply_blending_updates_chain_and_preserved_descriptor` |
