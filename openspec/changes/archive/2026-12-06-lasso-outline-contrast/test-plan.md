# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `lst_adaptive_dark` | Ask the outline colour rule for a near-black background. | The base is near-white and the dash is near-black. | `tst_lasso_outline_contrast::darkBackgroundUsesWhiteBase` |
| `lst_adaptive_light` | Ask the outline colour rule for a near-white background. | The base is near-black and the dash is near-white. | `tst_lasso_outline_contrast::lightBackgroundUsesBlackBase` |
| `lst_adaptive_muted` | Ask the rule for grey and near-grey backgrounds, including mid-grey. | The base is neutral black or white, chosen by the stronger contrast, and is not a coloured hue. | `tst_lasso_outline_contrast::mutedAndMidGreyUseNeutralStroke` |
| `lst_adaptive_saturated` | Ask the rule for saturated midtone backgrounds. | The base hue is the complement of the background hue and the dash is black or white. | `tst_lasso_outline_contrast::saturatedMidtoneUsesComplementaryHue` |
| `lst_adaptive_trace` | Draw one adaptive lasso preview across a seed image with dark, light, mid-grey, muted, and saturated bands; grab the canvas and inspect the line in each band. | Each band shows the locally chosen base or dash colour, not the old fixed pair. | `tst_lasso_outline_contrast::oneTraceAdaptsAcrossBands` |
| `lst_adaptive_scope` | Draw a marquee preview over a coloured seed and inspect its pixels; draw lasso previews with all three lasso tools and confirm they are adaptive. | The marquee keeps the fixed outline; the three lasso previews report the adaptive state. | `tst_lasso_outline_contrast::onlyLassoPreviewsAdapt` |
| `lst_adaptive_commit` | Complete and cancel lasso gestures with the adaptive preview active. | The selection, history, and cleared preview match the non-adaptive behavior. | `tst_lasso_outline_contrast::commitAndCancelAreUnchanged`, `tst_selection_aa::lassoAntiAliasCommitsPartialCoverage` |

## Verification record

- `bash scripts/with-build-lock.sh -- bash -c 'cmake -S . -B build -G Ninja && cmake --build build --parallel'`: passed.
- `bash scripts/with-build-lock.sh -- env QT_QPA_PLATFORM=offscreen LC_ALL=C ./build/crates/pictura-app/cpp/tests/tst_driver_selection --suite tst_lasso_outline_contrast`: 10 passed, 0 failed. The trace case also re-checks the local base after a 0.75 zoom and a pan offset.
- `tst_selection_preview`: 33 passed. `tst_selection_aa`: 11 passed. `tst_selection_alt`: 7 passed. `tst_selection_move`: 4 passed. `tst_single_line_marquee`: 27 passed.
- `ctest --test-dir build -R '^(tst_lasso_outline_contrast|tst_selection_preview|tst_selection_aa|tst_selection_alt|tst_selection_move)$'`: 5/5 passed.
- `cargo fmt --all -- --check`: passed.
- `openspec validate --all --strict`: 585/585 items passed after archive.
- `bash scripts/check-file-size.sh`: passed. `image_view.h` stays at the 1200-line budget; the adaptive preview lives in `image_view_lasso_outline.cpp`.
- `bash scripts/guard.sh`: passed.
- `python3 scripts/check-test-plan.py`: 1 change checked.
- `bash scripts/with-build-lock.sh -- cargo clippy --workspace --all-targets -- -D warnings`: blocked before any crate was checked by `cxx-qt-build` failing to create its `include_prefix` symlink under `target/debug` (`No such file or directory`). No Rust source changed; the C++ shell and tests build and run.
