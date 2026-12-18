# Test plan

Rust cases live in `crates/pictura-app/src/cxxqt_object/image_adjust/histogram/tests.rs`;
Qt cases in `crates/pictura-app/cpp/tests/tst_histogram_panel.cpp`.

| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| hist_adjustment_preview | Open a document, show an adjustment dialog with Preview on, change a pixel-layer parameter, wait for the preview and panel refresh. | The panel reports a preview pair, with the original bins at the pre-dialog levels and the adjusted bins at the previewed levels; the encoded read carries both plane sets. | `tst_histogram_panel::adjustmentDialogPreviewsBothHistograms`, `pictura-app::histogram_read_encodes_original_planes` |
| hist_adjustment_preview_cancel | Turn Preview off, turn it back on, then cancel the adjustment dialog. | Preview off and cancel each drop the adjusted overlay and leave the single original histogram. | `tst_histogram_panel::adjustmentDialogCancelRestoresOriginal` |
| hist_properties_preview | Select an adjustment layer in the Properties panel, drag a slider, process events so the live preview lands, and wait for the panel refresh. | The panel reports a preview pair, with the original bins before the gesture and the adjusted bins from the edited layer. | `tst_histogram_panel::propertiesEditPreviewsBothHistograms` |
| hist_properties_preview_end | Commit the Properties edit, then start another gesture and cancel it with Escape. | The commit leaves the single adjusted histogram; the cancel leaves the single original histogram. | `tst_histogram_panel::propertiesEditCommitAndCancelEndPreview` |
