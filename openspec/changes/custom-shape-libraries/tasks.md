## 1. Tests

- [x] Add Qt tests `tst_custom_shape_libraries::customShapeLibraries`, `tst_custom_shape_libraries::defineCustomShape`, and `tst_custom_shape_libraries::customShapeGeometry`, `tst_custom_shape_libraries::authoredProportions`, `tst_custom_shape_libraries::nonzeroShapeModes`, `tst_custom_shape_libraries::customShapeAppearance` for the scenario plan.
- [x] Add `pictura-core::compound_shape_coverage_respects_fill_rule` and `pictura-render::shape_layer_respects_authored_fill_rule`.
- [x] Add Rust tests `pictura-app::custom_shape_capture`, `pictura-app::mask_rule_capture_safety`, `pictura-app::custom_shape_curved_bounds`, `pictura-app::custom_shape_tiny_curve_bounds` and `pictura-codec::shape_from_paths_preserves_curves_and_rule` and `pictura-codec::native_shape_metadata_round_trips` for path round trip and extend `tst_preset_manager::appliesImportedPatternsAndCustomShape` for imported geometry.

- [x] Add `pictura-codec::standard_path_even_odd_reopen`, `pictura-codec::clipping_fill_does_not_change_path_rule`, and `pictura-codec::initial_fill_record_preserved`, `pictura-codec::initial_fill_zero_survives_other_path_edits`, `pictura-codec::standard_path_reserved_bytes_are_zero`, `pictura-codec::shape_path_coordinate_limits`, `pictura-codec::vector_mask_initial_fill_is_separate_from_rule`, `pictura-codec::standard_path_encoding_refuses_unrepresentable`, and `tst_custom_shape_libraries::standardPathFillReopen`, and `tst_custom_shape_libraries::initialFillPathUi`.

- [x] Add `pictura-codec::native_path_rule_marker_roundtrip` and `pictura-codec::native_path_rule_marker_stale`, and `pictura-codec::native_path_rule_marker_lifecycle`.

## 2. Implementation

- [x] Connect picker library actions to the shared preset store with safe failure handling.
- [x] Preserve newly authored NonZero path rules using a byte-bound path-specific native marker; document the standard-export limitation.
- [x] Preserve standard path fill and initial-fill semantics; guard unsupported source operations and 8.24 coordinates.
- [x] Capture selected paths as native shape presets and expose Define Custom Shape.
- [x] Implement proportional and available defined-size geometry.
- [x] Update the roadmap and parity trackers, preserving the category and built-in-size gaps.
- [x] Review source and resolve confirmed findings.
- [x] Normalize picker save paths before overwrite confirmation and use the stamped fill rule in shape thumbnails.
- [ ] Run the required formatting, build, and automated checks in an authorized environment.
- [ ] Complete the manual CS6 specimen comparison in the test plan.
- [ ] Archive this change after verification.
