# Test Plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `pane_settings_persist` | Change every added setting in the dialog, close the window and open a new one on the same profile. | The store and the new dialog hold the changed values. | `tst_preference_panes::settingsSurviveARestart` |
| `pane_menu_entries` | Trigger the five Edit > Preferences commands. | Each is enabled and opens its pane. | `tst_preference_panes::menuOpensEveryFilledPane` |
| `pane_settings_normalize` | Load a preferences file with out-of-range pane values. | Each value is clamped or replaced by its default. | `pictura-app::pane_settings_are_normalized` |
| `pane_export_clipboard` | Put another image on the system clipboard, turn Export Clipboard off, copy a selection and paste in place. Turn it on and copy again. | The other image stays and the paste adds the copied pixels. With the setting on, the copy reaches the system clipboard. | `tst_preference_panes::exportClipboardOffKeepsTheSystemClipboard` |
| `pane_reset_warnings` | Suppress the four messages, open General and click the button. | All four are enabled in the store and the button is disabled. | `tst_preference_panes::resetWarningsRestoresEveryMessage` |
| `pane_canvas_colors` | Enter each screen mode with Default, then choose a colour per mode and enter them again. | The canvas shows the automatic colours, then the chosen ones; Default restores the theme shade. | `tst_preference_panes::canvasColorPerScreenMode` |
| `pane_tool_tips` | Request a tool tip with the setting off, then on. | None appears, then one does. | `tst_preference_panes::toolTipsFollowTheSetting` |
| `pane_transformation_values` | Show a drag value for each position and for Never. | Only the chosen quadrant beside the pointer changes; Never draws nothing. | `tst_preference_panes::transformationValuesFollowTheSide` |
| `pane_save_as_folder` | Open Save As for a saved document with the setting on, then off. | It starts at the document path, then at the last used folder with the same name. | `tst_preference_panes::saveAsFollowsTheFolderSetting` |
| `pane_last_used_folder` | Move a save dialog to another folder and cancel it, then repeat and accept. | The last used folder is unchanged, then is the chosen one. | `tst_preference_panes::acceptedDialogsSetTheLastUsedFolder` |
| `pane_recent_count` | List five files, set the length to three, then zero, then open a file. | Three remain, then none, and the opened file is not added. | `tst_preference_panes::recentListHonoursItsLength` |
| `pane_type_unit` | Commit 36 px type in a 144 ppi document, switch to Points, leave the fields untouched, then type 24, 30 px and, in the options bar, 20. | Both fields show 18 and the layer does not change; the typed sizes store 48, 30 and 40 px. | `tst_preference_panes::typeFieldsUseTheTypeUnit` |
| `pane_preset_resolutions` | Set print 150 and screen 96, open New and choose U.S. Paper, then Web. | Letter opens at 150 ppi and 640 x 480 at 96 ppi. | `tst_preference_panes::presetsUseThePresetResolutions` |
| `pane_overlay_appearance` | Show a smart guide and a slice, change both colours, then turn slice numbers off. | The lines take the new colours and the number badge disappears. | `tst_preference_panes::overlaysFollowTheChosenAppearance` |
| Theme applies at startup | Open the frame after a stored theme is restored. | The chrome uses the restored theme. | `tst_theme_apply::chromeBuiltUnderRestoredTheme` |
| Brightness shortcut steps the level | Press Shift+F2, then Shift+F1. | The level steps up, then down. | `tst_preferences_ui::brightnessShortcutStepsLevel` |
| Brightness persists | Change the level and read the store. | The level is stored. | `tst_preferences_ui::brightnessSpinBoxStepsAndAligns` |
| `brightness_pref_field` | Open Interface and step the Brightness field. | The field aligns with Theme, the shell restyles and the level persists. | `tst_preferences_ui::brightnessSpinBoxStepsAndAligns` |
| `m41_prefs` | Open the dialog, check which pane holds each control, and turn Use Shift Key For Tool Switch off. | The controls sit on their panes, the toolbox and store follow, and only Cursors and 3D are disabled. | `tst_preference_panes::controlsSitOnTheirPanes` |
| Zoom in by click | Click with the Zoom tool. | The zoom increases. | `tst_zoom_tool::plainClickZoomsInAtClick` |
| Zoom out by modified click | Alt-click with the Zoom tool. | The zoom decreases. | `tst_zoom_tool::altClickZoomsOutAtCentre` |
| `lct_zoom_cursor` | Click away from the centre. | The clicked point stays under the pointer. | `tst_zoom_tool::plainClickZoomsInAtClick` |
| `zta_zoom_out_centre` | Zoom out with the wheel and with Alt-click. | The document centre stays at the viewport centre. | `tst_zoom_tool::wheelZoomOutAnchorsAtCentre`, `tst_zoom_tool::altClickZoomsOutAtCentre` |
| `zta_marquee` | Drag a rectangle with Scrubby Zoom off. | The rectangle fills the viewport. | `tst_zoom_tool::marqueeFillsViewport` |
| `zta_click_steps` | Press and release at one point. | The zoom steps once. | `tst_zoom_tool::plainClickZoomsInAtClick` |
| `lct_wheel_shift` | Turn the wheel with Shift. | The step doubles. | `tst_zoom_tool::retainedWheel` |
| `lct_wheel_alt_pan` | Turn the wheel with Alt. | The canvas pans horizontally. | `tst_zoom_tool::retainedWheel` |
| `lct_wheel_ctrl_alt_pan` | Turn the wheel with Ctrl+Alt. | The canvas pans vertically. | `tst_zoom_tool::retainedWheel` |
| `lct_wheel_side_pan` | Send a side-wheel event. | The canvas pans horizontally. | `tst_zoom_tool::retainedWheel` |
| `lct_pan_margin` | Pan far past each edge. | At least 96 logical pixels stay visible. | `tst_zoom_tool::retainedClamp` |
| `lct_zoom_clamp` | Zoom out at a corner. | The offset is clamped. | `tst_zoom_tool::retainedClamp` |
| `lct_fit_within` | Fit the document. | The canvas stays visible. | `tst_zoom_tool::retainedClamp` |
| `zoom_click_centres` | Turn the setting on and click away from the centre. | The canvas zooms one step and the point lies at the viewport centre. | `tst_zoom_tool::clickedPointMovesToCentre` |
| `zoom_wheel_off` | Turn wheel zoom off and turn the wheel plainly, with Ctrl and with Alt. | The canvas scrolls vertically, scrolls horizontally and zooms. | `tst_zoom_tool::wheelScrollsWhenZoomIsOff` |
| `column_preferences` | Edit Column Size, reopen the page and use Columns in Image Size. | The values persist and set the width; Type and the preset resolutions are enabled. | `tst_image_ops::imageSizePicasAndColumns` |
| Pick a unit and point size on the page | Pick Points and Traditional on the page, Centimeters from a ruler, and double-click a ruler. | The rulers, the store and the page agree, and the page opens. | `tst_rulers_guides::unitsPreferences` |
