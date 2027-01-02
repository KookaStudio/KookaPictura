# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `raw_dialog_tabs_fit_icons` | the dialog is shown and then widened | every tab keeps the same icon-sized width and the strip has empty space after the last tab | `tst_acr_dialog::tabStripFitsIcons` |
| `raw_dialog_tabs_ui_scale` | the dialog opens at 75%, 100% and 150% UI scale | the icons scale with the tabs and have equal padding on both sides | `tst_acr_controls::tabIconsFollowUiScale` |
| `raw_dialog_tab_colours` | the dialog is shown | an inactive tab and the empty part of the strip have the same darker strip colour | `tst_acr_dialog::tabStripFitsIcons` |
| `raw_dialog_selected_tab` | the dialog is shown in each theme family | the selected tab has the `surface-tab-active` colour and differs from the inactive tabs | `tst_acr_controls::selectedTabStandsOutInEveryTheme` |
| `raw_dialog_panel_colours` | the Basic tab is shown | the panel has the dialog background colour and its separators have the `raw-strip` colour | `tst_acr_controls::settingsPanelUsesWorkspaceColours` |
| `raw_dialog_buttons_centred` | the Basic tab or the HSL / Grayscale tab is shown | its Auto and Default buttons, taken together, are centred in the panel | `tst_acr_controls::autoAndDefaultAreCentred` |
| `raw_dialog_column_width` | the dialog opens for a filter or for a raw file at 100% UI scale | the settings column is about 320 px wide and no panel is wider than the space it has | `tst_acr_controls::settingsColumnWidth` |
| `raw_dialog_column_grows` | a panel needs more than the default width | the column widens so the whole panel is visible, and returns to its default width when the need goes away | `tst_acr_controls::columnGrowsForWidePanels` |
| `raw_dialog_basic_track_colours` | the Basic tab is shown for a filter or for a raw file | the Temperature, Tint, Exposure, Shadows, Blacks, Highlights and Whites tracks start and end in their stated colours | `tst_acr_controls::basicTrackColours` |
| `raw_dialog_dashed_tracks` | the Contrast and Clarity tracks are drawn | both halves have alternating black and white dashes that are faint near the start and full strength at the end | `tst_acr_controls::contrastTracksEndInDashes` |
| `raw_dialog_spectrum_tracks` | the Vibrance and Saturation tracks are drawn | the full track passes through red, yellow, green, cyan, blue and magenta | `tst_acr_controls::saturationTracksEndInSpectrum` |
| `raw_dialog_untinted_tracks` | a Basic slider moves from its minimum to its maximum | the track colours away from the pointer stay the same | `tst_acr_controls::basicTracksIgnoreValue` |
| `raw_dialog_tracks_against_panel` | the Basic tab is shown in each theme family | the start and end of every track differ from the panel background | `tst_acr_controls::basicTrackColours` |
| `raw_lens_edit` | a user types, steps or drags a Purple or Green Hue limit | the two fields and pointers stay ordered, clamped and synchronized with both setting keys | `tst_acr_controls::editHueRanges` |
| `raw_slider_feedback` | a user changes a Basic slider and presses its pointer | the ramp is unchanged across the full width away from the pointer and the pointer changes appearance while pressed and when disabled | `tst_acr_controls::sliderFeedback` |
| `raw_panel_icons` | the user inspects the tab bar, Detail and Lens and toggles histogram triangles | tabs carry function-specific icons, Detail grooves are solid grey, Lens shows distortion cues and separate hue ramps, and clipping toggles remain functional | `tst_acr_controls::rawPanelIcons` |
| `raw_parametric` | the user hovers and drags the three split handles | their values appear on the right, handles stay ordered and four black-to-white tone sliders remain | `tst_acr_dialog::parametricThresholds` |
| `raw_points` | selected point coordinates are edited | the point and curve settings update | `tst_acr_dialog::pointCurveFields` |
| `raw_navigation` | the user zooms with the shared field, mouse or keyboard (including shifted plus) and pans with the middle button | zoom and position follow the navigation controls | `tst_acr_dialog::previewNavigation` |
| `raw_comparison_icons` | the toolbar and comparison actions are used | icons identify their actions and comparison state | `tst_acr_dialog::previewComparisonIcons` |
| `raw_detail_zoom` | a large translucent layer preview is magnified | the visible region uses the appropriate detail level without compositing the thumbnail twice | `tst_acr_dialog::previewDetailZoom` |
| `rb_baseline` | Show preview and OK | Bottom controls align | `tst_acr_dialog::bottomControlsShareABaseline` |
| `rb_size_grip` | Show dialog | Grip below OK | `tst_acr_dialog::sizeGripSitsBelowOk` |
