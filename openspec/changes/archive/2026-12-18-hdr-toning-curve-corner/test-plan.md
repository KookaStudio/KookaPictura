# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `toning_axis` | `ToningAxis::of` on `[0.3, 5.0]`, `[1.0]`, `[0.0, 0.5]`. | `-2..=3`; one EV; starts at `-12`. | `pictura-core::toning_axis_spans_whole_evs` |
| `toning_identity` | `toning_gain` with an identity curve over 58 luminances; f32 and 8-bit Local Adaptation with identity samples vs `None`. | Gains are 1 (1e-5); outputs equal. | `pictura-core::identity_curve_keeps_luminance`, `pictura-adjust::identity_toning_curve_matches_no_curve`, `pictura-filters::identity_toning_curve_matches_no_curve` |
| `toning_remap` | Curve `t → t + 0.25·sin(πt)`-like raise of the midpoint; gains at axis ends and middle. | Ends gain 1; middle lands at `min_ev + curve(0.5)·span`. | `pictura-core::toning_curve_remaps_on_the_ev_axis` |
| `toning_histogram` | `toning_histogram` of 100 spread luminances. | Bins sum to 100; min in bin 0, max in bin 255. | `pictura-core::toning_histogram_bins_every_sample` |
| `toning_applies` | Horizontal ramp, RGBA; filter and f32 method with a raising curve vs none. | Mid-ramp luminance higher with the curve; alpha identical. | `pictura-adjust::local_adaptation_applies_toning_curve`, `pictura-filters::hdr_toning_applies_toning_curve` |
| `toning_refused` | Curve with `-0.1`, `1.5`, NaN in each operator. | `InvalidParams` from both. | `pictura-core::bad_toning_curve_is_refused`, `pictura-adjust::bad_local_adaptation_parameters_are_refused`, `pictura-filters::rejects_out_of_range_params` |
| `rolloff_continuous` | Sample `local_adaptation_rolloff` from -2 to 4 in 0.001 steps; run the 8-bit filter on a 0..255 grey ramp and the f32 method on a 0.05..8 ramp, both with exposure +1.5. | Output in `0..=1`, monotone, no jump past the ramp step; bright end white. Each test fails on the old fold-back shoulder. | `pictura-core::rolloff_is_continuous_and_monotone`, `pictura-filters::highlights_roll_off_without_a_step`, `pictura-adjust::local_adaptation_highlights_roll_off_without_a_step` |
| `corner_per_point` | CurveWidget with points 0,(51,128),(178,153),1 (levels); slope ratio across point 1 smooth, then with point 1 a corner; Delete point 1. | Smooth: slopes match (ratio > 0.5); corner: samples 0..51 on the chord and the slope drops at point 1 (ratio < 0.5); point 2 not a corner; flags gone after removal. | `tst_hdr_toning_curve::cornerIsPerPoint` |
| `ev_histogram` | Page `setHistogram` with `[-3, 2, bins…]`. | Curve's EV tick count is 5; bins shown. | `tst_hdr_toning_curve::pageShowsEvHistogram` |
| `corner_selection` | Select nothing, endpoint, interior point; edit; Reset. | Corner enabled only for the interior point; `lut()` empty at identity, 256 after the edit, empty after Reset with no corners. | `tst_hdr_toning_curve::cornerFollowsSelectionAndResetClears` |
| `toning_dialog_presets` | HDR Toning dialog: move a curve point, then choose City Twilight. | Preset Custom after the edit; identity curve after the preset. | `tst_hdr_toning_curve::toningPresetsResetTheCurve` |
| `toning_dialog_applies` | Ramp image; accept with an edited curve; undo; accept with identity. | One `HDR Toning` state each time; mid-ramp pixel differs. | `tst_hdr_toning_curve::toningDialogAppliesTheCurve` |
| The bit-depth commands require a 32-bit document | Trigger `Image > Mode > 16 Bits/Channel` on an 8-bit document | No dialog; one `Convert Mode` state | `tst_hdr_conversion::non32BitConvertsWithoutDialog` |
| The dialog exposes the four methods and gates their fields | Cycle the Method combo | Local Adaptation: nine controls plus the curve point's Input/Output; Exposure and Gamma two; automatic none | `tst_hdr_conversion::methodComboGatesFields` |
| The dialog defaults to Local Adaptation | Open the dialog | Local Adaptation with `Default` values and no curve | `tst_hdr_conversion::defaultsToLocalAdaptation` |
| The dialog converts a 32-bit document | Accept with Exposure and Gamma; check pixels, depth, history | Pixels follow the method; one `HDR Conversion` state | `tst_hdr_conversion::acceptConvertsWithSelectedMethod` |
| A failed conversion does not record history | Bridge with radius 0 | No state; still 32-bit | `tst_hdr_conversion::failedConversionRecordsNoHistory` |
| `conversion_curve_page` | Dialog on a 32-bit document; edit a curve point. | Curve page with EV ticks > 0 and non-zero bins; `spec().curve` has 256 samples. | `tst_hdr_conversion::localPageShowsToningCurve` |
| `conversion_curve_applies` | Two equal 32-bit docs; Local Adaptation with a raising curve and without. | Both succeed; curved pixel brighter. | `tst_hdr_conversion::convertsWithToningCurve`, `pictura-render::local_adaptation_conversion_applies_toning_curve` |
| Each method converts a 32-bit document | Unchanged | Unchanged | `pictura-render::hdr_conversion_methods_convert` |
| A converted layered document is flattened | Unchanged | Unchanged | `tst_hdr_conversion::acceptConvertsWithSelectedMethod` |
| Highlight Compression keeps midtones and maps white | Unchanged | Unchanged | `pictura-adjust::highlight_compression_keeps_midtones_and_maps_white` |
| Equalize Histogram keeps a uniform input finite | Unchanged | Unchanged | `pictura-adjust::equalize_histogram_keeps_uniform_input_finite` |
| Local Adaptation leaves alpha untouched | Unchanged | Unchanged | `pictura-render::local_adaptation_leaves_alpha_untouched` |
| Extra planes are copied for every method | Unchanged | Unchanged | `pictura-render::hdr_conversion_copies_extra_planes` |
| An edited document converts its current composite | Unchanged | Unchanged | `pictura-render::edited_document_converts_current_composite` |
| Bad method parameters are refused | Unchanged | Unchanged | `pictura-render::hdr_conversion_refuses_bad_parameters`, `pictura-adjust::bad_local_adaptation_parameters_are_refused` |
| Toggle HDR source inclusion | Unchanged | Unchanged | `tst_merge_to_hdr::togglesSourcesAtTwo`, `pictura-core::merges_two_included_exposures` |
| Edit the HDR tone curve | Insert/move a point, edit percentages, set Corner on the selected point, reset. | Corner marks only that point; preview changes; reset restores identity. | `tst_merge_to_hdr::editsToneCurve`, `tst_merge_to_hdr::loadsLegacyTonePreset`, `pictura-app::hdr_tone_curve_preserves_headroom` |
| `merge_corner_presets` | Load a preset with `toneCorners` `[false,true,false,false]`, save it with Save Preset…, then load one with three points and `toneCorner: true`. | Flags restored; the saved file has four `toneCorners` and `toneCorner: true`; interior point of the second is a corner. | `tst_merge_to_hdr::loadsPerPointCornerPresets` |
| Toning Curve looks plausible on a real HDR | Open a real 32-bit EXR/HDR, Image > Mode > 8 Bits, drag the curve, toggle Corner. | Histogram shape and EV ticks match the image; edits darken/brighten the expected tones. | manual: visual judgement of an approximated closed CS6 operator on a real image |
