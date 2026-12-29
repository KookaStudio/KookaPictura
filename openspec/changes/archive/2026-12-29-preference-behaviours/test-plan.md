# Test Plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `pane_beep_when_done` | Run a long job with the setting off, then on; run a short job, a batch of two, and a long job that is cancelled. | Only finished long jobs schedule a beep, and a batch shares one. | `tst_preference_behaviours::longJobsBeepWhenDone` |
| `pane_dynamic_sliders` | Drag the hue ramp of the Color panel with the setting on, then off. | The field follows the drag, then waits for the release. | `tst_preference_behaviours::slidersFreezeDuringADrag` |
| `pane_text_shadows` | Turn the setting on and off while a panel label and a label outside the panels are visible. | Only the panel label gains lighter pixels, and it returns to its first look. | `tst_preference_behaviours::panelLabelsGainAWhiteEdge` |
| `pane_extension_case` | Open Save As for `shot.png` with Use Upper Case, save to the resulting path, then switch to Use Lower Case. | The dialog proposes and the file is written as `shot.PNG`; with lower case it proposes `shot.png`. | `tst_preference_behaviours::saveAsUsesTheChosenExtensionCase`, `tst_preference_behaviours::theSaveDialogShowsTheNameItWrites`, `tst_preference_behaviours::theOverwriteQuestionNamesTheFileWritten` |
| `pane_slice_badges` | Draw an Image and a No Image slice, then turn the setting off. | The badges differ; with the setting off both are gone and the number stays. | `tst_preference_behaviours::badgesTellTheSliceContent` |
| `pane_slice_content` | Ask a document with an Image and a No Image slice about each index. | Only the No Image slice is reported. | `pictura-app::only_a_no_image_slice_reports_no_image` |
| `pane_export_clipboard` | Put another image on the system clipboard, turn Export Clipboard off, copy a selection and paste in place. Turn it on and copy again. | The other image stays and the paste adds the copied pixels. With the setting on, the copy reaches the system clipboard. | `tst_preference_panes::exportClipboardOffKeepsTheSystemClipboard` |
| `pane_reset_warnings` | Suppress the four messages, open General and click the button. | All four are enabled in the store and the button is disabled. | `tst_preference_panes::resetWarningsRestoresEveryMessage` |
| `pane_canvas_colors` | Enter each screen mode with Default, then choose a colour per mode and enter them again. | The canvas shows the automatic colours, then the chosen ones; Default restores the theme shade. | `tst_preference_panes::canvasColorPerScreenMode` |
| `pane_tool_tips` | Request a tool tip with the setting off, then on. | None appears, then one does. | `tst_preference_panes::toolTipsFollowTheSetting` |
| `pane_transformation_values` | Show a drag value for each position and for Never. | Only the chosen quadrant beside the pointer changes; Never draws nothing. | `tst_preference_panes::transformationValuesFollowTheSide` |
| `pane_save_as_folder` | Open Save As for a saved document with the setting on, then off. | It starts at the document path, then at the last used folder with the same name. | `tst_preference_panes::saveAsFollowsTheFolderSetting` |
| `pane_last_used_folder` | Move a save dialog to another folder and cancel it, then repeat and accept. | The last used folder is unchanged, then is the chosen one. | `tst_preference_panes::acceptedDialogsSetTheLastUsedFolder` |
| `pane_recent_count` | List five files, set the length to three, then zero, then open a file. | Three remain, then none, and the opened file is not added. | `tst_preference_panes::recentListHonoursItsLength` |
| `pane_overlay_appearance` | Show a smart guide and a slice, change both colours, then turn slice numbers off. | The lines take the new colours and the number badge disappears. | `tst_preference_panes::overlaysFollowTheChosenAppearance` |
