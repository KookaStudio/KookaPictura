# Tasks

## 1. Tests

- [x] 1.1 Add the Qt Test suite `tst_lasso_outline_contrast` covering the dark, light, muted, saturated, one-trace, scope, and commit/cancel scenarios from the test plan.
- [x] 1.2 Register the new suite in the selection driver list and verify the file stays inside its size ceiling.

## 2. Adaptive outline

- [x] 2.1 Add `ImageView::lassoOutlineColorsFor` and the local colour rule: neutral black/white by contrast for low saturation, white for dark, black for light, complementary hue for saturated midtones, and a contrasting dash.
- [x] 2.2 Record the displayed surface (present crop, single-channel image, or stored image) for one paint and map document points to its pixels.
- [x] 2.3 Move the live-preview painting into a dedicated translation unit, keep the existing fixed outline for non-adaptive previews, and draw the adaptive outline in device-space chunks with the animated dash phase.
- [x] 2.4 Add `setLassoPreview` / `setLassoShapePreview`, clear the adaptive flag with the preview, and route the Lasso, Polygonal Lasso, and Magnetic Lasso handlers through them.

## 3. Verification

- [x] 3.1 Build the shell and run `tst_lasso_outline_contrast` and the neighboring selection suites.
- [x] 3.2 Run `cargo fmt --all`, `openspec validate --all --strict`, and the file-size/guard/test-plan checks. The workspace clippy command was attempted twice but its `cxx-qt-build` include symlink step fails before any crate is checked; no Rust file changed.
- [x] 3.3 Archive the change and update the verification record.
