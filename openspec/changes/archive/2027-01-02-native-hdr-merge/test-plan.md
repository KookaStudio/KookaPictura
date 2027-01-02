# Merge to HDR

| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| Reject two sources | Select two files | Picker prevents acceptance | `tst_merge_to_hdr::rejectsTwoSources` |
| Reject a high-depth source | Supply a PNG declaring unsupported 12-bit samples | Warning identifies the unsupported depth and no document opens | `tst_merge_to_hdr::rejectsUnsupportedDepth` |
| Merge native sources | Merge adjacent deep codes and float highlights | Differences and headroom survive | `tst_merge_to_hdr::mergesDeepSources`, `pictura-core::native_samples_keep_precision`, `pictura-core::fits_integer_response_around_float_median` |
| Estimate missing exposure values | Open untagged bracket | Estimated preview appears | `tst_merge_to_hdr::estimatesMissingExposure` |
| Add clean saved open documents | Add open images | Only saved inputs appear | `tst_merge_to_hdr::addsCleanSavedDocuments` |
| Recover scene radiance | Merge synthetic exposures | Analytical radiance recovered | `pictura-core::recovers_scene_radiance` |
| Reuse a response curve | Replay saved curve | Same output | `pictura-core::replays_saved_curve` |
| Recover a translated exposure | Align shifted samples | Shift corrected | `pictura-core::recovers_translation` |
| Reject failed alignment | Align flat images | No document added | `tst_merge_to_hdr::alignmentFailureIsAtomic` |
| Resolve conflicting moving pixels | Choose ghost base | Base wins | `pictura-core::selects_base_on_disagreement` |
| Fall back for saturated and transparent samples | Fuse zero-weight samples | Deterministic fallback | `pictura-core::saturation_and_alpha_fallback` |
| Adjust preview brightness | Change EV | Only display changes | `tst_merge_to_hdr::previewBrightness` |
| Publish or cancel the merge | Accept then cancel | One document | `tst_merge_to_hdr::publishesOrCancels` |
| Inspect temporary layers and final background | Inspect layer stack | Stack becomes Background | `tst_merge_to_hdr::temporaryStackAndBackground` |
| Reject an over-budget job | Refuse working memory | No output | `tst_merge_to_hdr::budgetFailureIsAtomic` |
| Reopen the preview white point | Save and open PSD, PSB and TIFF | EV and floats retained | `tst_merge_to_hdr::reopensWhitePoint`, `pictura-codec::float_tiff_retains_native_samples`, `pictura-codec::float_tiff_distinguishes_opacity_from_extra_channels` |
