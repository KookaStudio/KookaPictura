# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `raw_lens_edit` | Edit, step and drag both Lens ranges | Ordered fields and keys | `tst_acr_controls::editHueRanges` |
| `raw_slider_feedback` | Press and disable a Basic slider | Accent extent and pointer state change | `tst_acr_controls::sliderFeedback` |
| `raw_dialog_reset` | Default Lens then reset edits | Only Lens clears before all settings return | `tst_acr_controls::panelDefaultsAndReset` |
| `raw_dialog_file_preset` | Save, change, reload, try malformed JSON, invalid settings and reversed Lens ranges | Settings and controls survive each rejected file | `tst_acr_controls::presetFiles` |
| `raw_dialog_fit` | Zoom, fit, set comparison programmatically and toggle | Fit and Before/After are visible | `tst_acr_controls::fitAndCompare` |
