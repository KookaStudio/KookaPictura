# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `sfa_mask_paint` | Paint, fill, and erase on the Smart Filter mask. | Coverage and composite change while the layer's pixels remain intact. | `tst_layers_smart_filters::paintSmartFilterMaskCoverageUndoAndPersist`, `tst_layers_smart_filters::fillAndEraseSmartFilterMask` |
| `sfa_mask_filter` | Preview, cancel, and commit a Gaussian Blur on the mask. | Coverage previews and commits, cancel restores it, and layer pixels remain intact. | `pictura-app::a_filter_previews_and_commits_on_the_filter_mask` |
| `sfa_mask_undo_persist` | Paint a filter mask, undo and redo, then save and reopen PSD and PSB. | Mask coverage and the composite round-trip. | `tst_layers_smart_filters::paintSmartFilterMaskCoverageUndoAndPersist`, `pictura-render::editing_filter_mask_changes_composite_and_round_trips` |
| `sfa_retained_mask_samples` | Edit one sample inside the stored bounds, then one beyond them. | Only the dirty samples change. Stored bounds expand only for the second edit, and the exterior value survives. | `pictura-render::filter_mask_patch_preserves_retained_samples` |
| `sfcm_distinct_mask_targets` | Click the filter mask of a Smart Object with a raster mask, then click the raster mask. | The current mask alone has the active indicator after each click. | `tst_layers_smart_filters::onlyTargetedMaskThumbnailIsActive` |
| `sfcm_shift_mask_bypass` | Shift-click a mask covering part of a filtered Smart Object twice. | The first click restores unmasked filtering, keeps the group enabled, and marks the thumbnail disabled. The second restores the original output and clears the disabled state. | `tst_layers_smart_filters::shiftClickBypassesOnlyTheFilterMask` |
