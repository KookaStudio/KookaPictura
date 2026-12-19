# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `sfa_live_stroke_shares_coverage` | Apply two samples of an exact Smart Filter mask stroke and cancel. | Live coverage shares the working plane, and cancellation restores display, storage and history. | `pictura-app::filter_mask_stroke_shares_working_coverage`, `tst_layers_smart_filters::paintSmartFilterMaskCoverageUndoAndPersist` |
| `sfa_region_mask_mix` | Render a small region of a filtered layer through the CPU and GPU source paths, then change the mask. | Prepared source bounds match the region, cached filter pixels are reused, and regional output matches the full render crop. | `pictura-render::masked_smart_filter_prepares_only_the_requested_region` |
