# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `raw_dialog_tabs_fit_icons` | Open the dialog, then widen the tab strip | Tab widths do not change and space remains after the last tab | `tst_acr_dialog::tabStripFitsIcons` |
| `raw_dialog_tab_colours` | Open the dialog and look at an inactive tab and the end of the strip | Both have the dock group strip colour | `tst_acr_dialog::tabStripFitsIcons` |
| `raw_dialog_selected_tab` | Open the dialog in each theme | The selected tab stands out from the strip | `tst_acr_controls::selectedTabStandsOutInEveryTheme` |
| `raw_dialog_panel_colours` | Open the Basic tab | Panel gray background, separators one shade darker | `tst_acr_controls::settingsPanelUsesWorkspaceColours` |
| `raw_dialog_buttons_centred` | Open the Basic tab, then HSL / Grayscale | Auto and Default are centred | `tst_acr_controls::autoAndDefaultAreCentred` |
| `raw_dialog_column_width` | Open the dialog from the filter and for a raw file, and visit every tab | The column is about 320 px and nothing is clipped | `tst_acr_controls::settingsColumnWidth` |
| `raw_dialog_click_selects` | Click Contrast's field, a brush option and the zoom box, then drag across part of a value | A click selects everything, a drag selects part | `tst_acr_controls::clickSelectsNumericValue` |
| `raw_dialog_plus_sign` | Set positive, negative and zero values, then type `12` and `+7` | `+12`, `-12`, `0`, `+7`; Sharpening Amount has no sign | `tst_acr_controls::signedFieldsShowPlus` |
| `raw_dialog_slider_geometry` | Look at a slider and a range slider | 6 px track, 1 px outline, pointer tip at the top of the track | `tst_acr_controls::sliderTrackAndPointerGeometry` |
| `raw_dialog_slider_activates_field` | Press, drag and release a slider, then type a number | The field stays focused and selected, and the number replaces the value | `tst_acr_controls::sliderDragActivatesField` |
| `raw_dialog_column_grows` | Add wide contents to a panel, then remove them | The column widens to show the whole panel, then returns to 320 px | `tst_acr_controls::columnGrowsForWidePanels` |
| `raw_dialog_name_scrub_activates_field` | Click Contrast's track, drag the Shadows name, type `9` | Shadows is 9 and Contrast is unchanged | `tst_acr_controls::nameScrubActivatesField` |
| `raw_dialog_tabs_ui_scale` | Open the dialog at 75%, 100% and 150% UI scale | Icons scale and stay centred in their tabs | `tst_acr_controls::tabIconsFollowUiScale` |
| Appearance across themes | Open the dialog in Dark, Light and Flamingo | Tabs, panel, separators and sliders read clearly | manual: legibility and visual balance need a person to judge |
