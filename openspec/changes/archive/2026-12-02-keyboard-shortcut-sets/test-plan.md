# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| kss_set_menu | Save two sets, open the dialog. | Defaults first, then both sets. | `tst_shortcut_sets::setMenuListsSavedSets` |
| kss_switch | Choose a saved set that binds a command. | Command shows the set binding; others default. | `tst_shortcut_sets::switchingSetLoadsBindings` |
| kss_switch_prompt | Edit a saved set, choose another, answer Save. | Prompt appears, first set written, second loaded. | `tst_shortcut_sets::switchingModifiedSetAsksToSave` |
| kss_cancel | Edit a set, choose another, answer Cancel. | Previous set and edits kept. | `tst_shortcut_sets::cancelKeepsActiveSet` |
| kss_modified | Change a binding, then Undo. | (modified) shown then cleared. | `tst_shortcut_sets::editMarksSetModified` |
| kss_save_defaults | Save Set on Photoshop Defaults, enter a name. | Name prompt, set saved and active. | `tst_shortcut_sets::saveOnDefaultsPromptsForName` |
| kss_save | Save, edit, save, Save As another name. | Sparse files written, new name active. | `tst_shortcut_sets::saveAndSaveAsWriteSets` |
| kss_name_refused | Save Set As with empty, long, and reserved names. | Warning, nothing written. | `tst_shortcut_sets::invalidOrReservedNameRefused` |
| kss_delete | Delete the active set. | File removed, Defaults active. | `tst_shortcut_sets::deleteSetRemovesFileAndRevertsToDefaults` |
| kss_persisted | Accept a set, relaunch the frame. | Same set active and listed. | `tst_shortcut_sets::activeSetSurvivesRelaunch` |
| kss_missing_set | Delete the active set file, relaunch. | Defaults active. | `tst_shortcut_sets::missingActiveSetFallsBackToDefaults` |
| kss_reset | Save a set, run the startup profile reset. | Shortcut set files removed. | `tst_preferences_reset::resetClearsShortcutSets` |
| kss_backup | Export with a set, delete it, import; import a backup without sets. | Set restored; older backup imports. | `tst_settings_backup::shortcutSetsRoundTrip` |
| kss_summarize | Summarize a set with a bound command. | Three sections, bound and unbound commands. | `tst_shortcut_sets::summarizeWritesAllThreeSections` |
| kss_summarize_escape | Summarize a set whose name has markup. | Escaped in the file. | `tst_shortcut_sets::summarizeEscapesMarkup` |
| kss_legacy_labels | Turn legacy on for an RGB document. | Rows Ctrl+~, Ctrl+1..3, alpha Ctrl+4; 100% on Ctrl+Alt+0. | `tst_shortcut_sets::legacyRelabelsChannelsAndMovesActualPixels` |
| kss_legacy_keys | Press Ctrl+1, Ctrl+`, Ctrl+5 from the canvas. | Red only, all channels, nothing. | `tst_shortcut_sets::legacyChannelKeysWorkFromCanvas` |
| kss_legacy_persisted | Accept the option, relaunch. | Still on. | `tst_shortcut_sets::legacyChoiceSurvivesRelaunch` |
| kss_legacy_not_in_sets | Turn legacy on, rebind New, save a set. | Set file lacks 100% and Reset Interface; label not modified. | `tst_shortcut_sets::legacyMoveIsNotSavedInSets` |
| kss_legacy_apply | Legacy on, switch to a workspace capturing a set; capture another. | 100% stays Ctrl+Alt+0; captured file lacks the move. | `tst_shortcut_sets::applyingSetUnderLegacyKeepsActualPixelsMoved` |
| kss_legacy_load | Legacy on, choose a saved set in the dialog. | 100% shows Ctrl+Alt+0; set not modified. | `tst_shortcut_sets::loadingSetUnderLegacyIsNotModified` |
| kss_legacy_startup | Store legacy on with no shortcut overrides, launch. | 100% holds Ctrl+Alt+0 and only 100% and Reset Interface are overridden. | `tst_shortcut_sets::startupDerivesLegacyMove` |
| kss_ws_dialog | Invoke New Workspace. | Name field, Keyboard Shortcuts checkbox, disabled Menus checkbox. | `tst_shortcut_sets::newWorkspaceDialogOffersCapture` |
| kss_ws_capture | Create a capturing workspace with a saved unchanged set active. | Workspace records the set name. | `tst_shortcut_sets::workspaceCapturesActiveSet` |
| kss_ws_capture_modified | Create a capturing workspace with edited live bindings. | Set named after the workspace saved and active. | `tst_shortcut_sets::capturingModifiedShortcutsSavesWorkspaceSet` |
| kss_ws_replace | Capture modified bindings in a workspace whose name matches another set; answer No, then Yes. | No keeps the set and saves "<name> shortcuts"; Yes replaces it. | `tst_shortcut_sets::captureAsksBeforeReplacingSet` |
| kss_ws_name_limit | Capture with a 64-character name whose generated names are taken. | Name ends " shortcuts 2" and is at most 64 characters. | `tst_shortcut_sets::captureKeepsGeneratedNamesWithinLimit` |
| kss_ws_save_failed | Capture while the shortcuts directory is unwritable. | Status message, no set recorded or active. | `tst_shortcut_sets::captureSaveFailureIsReported` |
| kss_ws_switch | Switch away and back to the capturing workspace. | Captured set applied. | `tst_shortcut_sets::switchingWorkspaceAppliesCapturedSet` |
| kss_ws_missing | Delete the captured set file, switch to the workspace. | Defaults apply and a status message names the set. | `tst_shortcut_sets::missingCapturedSetFallsBack` |
| kss_ws_store | Save and load a capturing and a plain workspace. | Only the first has a captured set. | `tst_shortcut_sets::workspaceStoreKeepsCapturedSet` |
| kss_ws_shortcut | Bind Ctrl+Shift+F7 to Painting and press it. | Painting active. | `tst_shortcut_sets::workspaceCommandTakesShortcut` |

Reviewer smoke. In Edit > Keyboard Shortcuts, save a set, press Summarize and open the HTML in a browser, toggle Use Legacy Channel Shortcuts and confirm the Channels panel labels and View > 100%, then create a workspace capturing shortcuts and switch between workspaces.

Manual rows: none; every scenario is automated. Visual review of the Summarize page and the dialog layout is the reviewer smoke above.
