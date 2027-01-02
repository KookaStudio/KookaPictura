## 1. Tests

- [x] 1.1 Add tst_acr_tools::whiteBalanceCasts for white balance direction.
- [x] 1.2 Add tst_acr_tools::samplerLifecycle for sampler lifecycle.
- [x] 1.3 Add tst_acr_tools::targetedDrag for targeted drag.
- [x] 1.4 Add tst_acr_tools::pinSelection for correction selection.
- [x] 1.5 Add tst_acr_tools::contextualOptions for contextual options.
- [x] 1.6 Add tst_acr_tools::brushMask, pictura-adjust::raw_brush_mask_order for brush mask.
- [x] 1.7 Add pictura-adjust::raw_brush_strength for brush strength.
- [x] 1.8 Add tst_acr_tools::gradientDirection, pictura-adjust::raw_gradient_weights for graduated end weights.
- [x] 1.9 Add tst_acr_tools::filterRefinement, pictura-adjust::raw_refined_filter for filter refinement.
- [x] 1.10 Add tst_acr_tools::spotSource, pictura-adjust::raw_spot_source for spot source.
- [x] 1.11 Add tst_acr_tools::eyeControls, pictura-adjust::raw_eye_modes for eye controls.
- [x] 1.12 Add tst_acr_tools::rangeControls, pictura-adjust::raw_range_weights for range filters.
- [x] 1.13 Add tst_acr_preview::comparisonMenu for comparison menu.
- [x] 1.14 Add tst_acr_tools::navigationKeys for navigation bindings.
- [x] 1.15 Add tst_acr_tools::toolKeys for tool bindings.
- [x] 1.16 Add tst_acr_tools::toolReplay, pictura-core::raw_tool_extensions, pictura-codec::raw_tool_extension_round_trip for settings replay.
- [x] 1.17 Add rawGeometry, raw_flip, raw_extra_effects, sampleFormats, guideAndFringe and migrate toolbar tests to a Raw fixture.

## 2. State and processing

- [x] 2.1 Preserve existing records and encode extended corrections in both state mirrors.
- [x] 2.2 Implement ordered brush coverage, range masks and graduated and radial processing.
- [x] 2.3 Implement the selected spot source and eye corrections.

## 3. Dialog

- [x] 3.1 Separate tool bindings and implement selection, contextual editing, movement, deletion and overlays.
- [x] 3.2 Correct white balance, sample management and targeted adjustments.
- [x] 3.3 Add the comparison menu, split rendering and focus-aware tool shortcuts.
- [x] 3.4 Integrate source resets and review ROADMAP and PARITY coverage.
- [x] 3.5 Decode compatible GDepth JPEGs, gate Depth per source and test range processing.
