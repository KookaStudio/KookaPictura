# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| mx_bar_order | Activate Mixer Brush and inspect the options bar. | Separate swatch and chevron, icon toggles, documented order and Custom preset. | `tst_mixer_brush::optionsBarOrderAndBindings` |
| mx_bar_bindings | Edit Mixer and tip options and toggle painting flags. | Each control updates its option and reflects shared brush changes. | `tst_mixer_brush::optionsBarOrderAndBindings` |
| mx_settings_panel_toggle | Toggle Brush Settings from its rail twice and from the expanded column twice. | The original Brush panel opens and closes in each layout. | `tst_mixer_brush::brushSettingsTogglesRailAndTabs` |
| mx_load_picker | Click the load swatch, sample red from the canvas and accept. | Eyedropper selected while open, solid red reservoir on accept, Mixer Brush restored and foreground and history unchanged. | `tst_mixer_brush::loadSwatchColorPicker` |
| mx_load_picker_cancel | Click the swatch with a varying load, sample and cancel or close. | Mixer Brush restored, reservoir and sampled texture unchanged. | `tst_mixer_brush::loadSwatchColorPicker` |
| mx_airbrush_hold | Hold a partially transparent dab and wait for build-up, then release. | Paint grows while held, exactly one history entry, no further dabs after release. | `tst_mixer_brush::airbrushBuildsUpWhileHeld` |
| mx_pressure_override | Paint at low pressure with the options-bar pressure override off and on. | The override produces a narrower dab without changing the stored dynamics. | `tst_mixer_brush::pressureSizeOverridesPreset` |
| lpn_scrub | Drag a numeric label past the dead zone. | The value changes live and commits on release. | `tst_mixer_brush::scrubbyLabelsShowCursor` |
| lpn_scrub_mod | Repeat a label drag with Shift and Ctrl. | Shift gives a larger step and Ctrl gives a smaller step. | `tst_mixer_brush::scrubbyLabelsShowCursor` |
| lpn_scrub_commit | Drag the layer opacity slider before releasing it. | The document edit is committed once, after release. | `tst_layers_preview_coalescing::opacityDragCoalescesPreview` |
| lpn_scrub_cursor | Find a numeric label and suffix and drag the label. | Both show the hand-and-arrows cursor, including while dragging. | `tst_mixer_brush::scrubbyLabelsShowCursor` |
