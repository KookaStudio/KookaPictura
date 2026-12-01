## Tests

- [x] 1.1 Add `pictura-app::gallery_smart_chain_preview`, `pictura-app::shear_smart_chain_preview`, `pictura-app::smart_chain_reedit_preview`, `pictura-app::smart_shear_reedit_hides_later_filters`, `pictura-app::reduced_smart_chain_preview`, `pictura-app::smart_shear_reduced_matches_reduced_cached_source`, `pictura-app::smart_reduced_offset_mask_matches_staged_reference`, `pictura-app::smart_chain_crop_preview`, `pictura-app::smart_chain_mask_preview`, and `pictura-app::pixel_layer_preview_unchanged`.
- [x] 1.2 Add `pictura-render::smart_preview_cache_budget`, `pictura-render::smart_staged_preview_uses_pinned_source_after_eviction`, `pictura-app::smart_preview_budget_fallback`, `pictura-app::smart_preview_unknown_record`, `pictura-app::smart_preview_colored_pencil`, `pictura-app::smart_preview_colored_pencil_crop_uses_layer_origin`, and `pictura-app::smart_colored_pencil_reedit_and_reduced_width`.
- [x] 1.3 Add `tst_smart_filter_apply::galleryPreviewMatchesCommitWithExistingChain`, `tst_smart_filter_apply::galleryReeditPreviewOmitsLaterFilters`, `tst_smart_filter_apply::shearPaneMatchesCommitWithExistingChain`, `tst_smart_filter_apply::shearCanvasReplacesOriginalTransparency`, and `tst_smart_filter_apply::smartPreviewBudgetFallback`.

## Implementation

- [x] 2.1 Render eligible Gallery and Shear previews from a ready chain or a bounded staged source, with an explicit unavailable fallback.
- [ ] 2.2 Verify the implementation, complete any remaining scope and archive the change.
