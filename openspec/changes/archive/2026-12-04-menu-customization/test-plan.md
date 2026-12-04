# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| mc_open | Trigger Edit > Menus…, then Edit > Keyboard Shortcuts…. | The first opens on an enabled, current Menus tab; the second on the shortcuts tab. | `tst_menu_customization::editMenusOpensMenusTab` |
| mc_shortcut | Load the catalogue defaults. | Edit > Menus… is implemented and holds Alt+Shift+Ctrl+M. | `tst_menu_customization::editMenusHasDefaultShortcut` |
| mc_app_list | Open the Menus tab on Application Menus. | Copy sits under Edit, visible, colour None. | `tst_menu_customization::applicationItemsGroupedByMenu` |
| mc_panel_list | Switch Menu For to Panel Menus. | New Layer… sits under Layers. | `tst_menu_customization::panelItemsGroupedByPanel` |
| mc_locked | Look at Menus… and Keyboard Shortcuts… in the Edit group. | Their Visibility toggles are disabled and on. | `tst_menu_customization::menusAndShortcutsStayVisible` |
| mc_hide_app | Hide File > New…, accept, open File, press Ctrl+N. | No New… item; Ctrl+N still runs New. | `tst_menu_customization::hiddenApplicationItemLeavesMenu` |
| mc_hide_panel | Hide the Layers panel's New Layer…, accept, open the flyout. | No New Layer… item; Show All Menu Items offered. | `tst_menu_customization::hiddenPanelItemLeavesFlyout` |
| mc_empty_submenu | Hide every Image > Mode item, open Image; show one again. | No Mode submenu, then the submenu returns. | `tst_menu_customization::emptySubmenuHides` |
| mc_show_all_item | Hide Copy, open Edit and File. | Edit ends with Show All Menu Items; File has none. | `tst_menu_customization::showAllAppearsOnlyWithHiddenItems` |
| mc_show_all | Choose Show All Menu Items, close, reopen. | Copy shows in the revealed menu, not in the reopened one. | `tst_menu_customization::showAllRevealsForOneOpening` |
| mc_ctrl_open | Open Edit with Ctrl held, then without. | Copy shows and Show All is absent; then Copy is hidden. | `tst_menu_customization::ctrlOpeningReveals` |
| mc_colour | Colour Copy Red, accept, open Edit. | The action carries Red and its row renders reddish. | `tst_menu_customization::colourIsDrawn` |
| mc_colour_off | Turn Show Menu Colors off in Interface preferences, open Edit, relaunch. | The row has no colour, and the preference stays off. | `tst_menu_customization::showMenuColorsOffDrawsNoColour` |
| mc_set_menu | Save two menu sets, open the tab. | Photoshop Defaults first, then both sets. | `tst_menu_customization::setMenuListsMenuSets` |
| mc_switch | Choose a set that hides Copy. | Copy off, other items default. | `tst_menu_customization::switchingLoadsMenuSet` |
| mc_switch_prompt | Edit a saved set, choose another, Cancel, then Save. | Cancel keeps the set and edits; Save writes it and loads the other. | `tst_menu_customization::switchingModifiedSetAsks` |
| mc_modified | Change Copy's colour, then set it back. | "(modified)" shown, then cleared. | `tst_menu_customization::editMarksMenuSetModified` |
| mc_save | Save Set on Defaults, Save Set As, Delete Set. | Sparse files written; deleted file gone; Defaults active. | `tst_menu_customization::saveSaveAsAndDelete` |
| mc_name_refused | Save Set As with empty, 65-character and reserved names. | Notice shown, nothing written. | `tst_menu_customization::invalidNamesRefused` |
| mc_persisted | Choose a set, hide another item, OK, relaunch. | Same set active, modified, item hidden. | `tst_menu_customization::customizationSurvivesRelaunch` |
| mc_missing_set | Make a set active, delete its file, relaunch. | Photoshop Defaults, every item visible. | `tst_menu_customization::missingMenuSetFallsBack` |
| mc_backup | Export with a menu set, delete it, import; import an older backup. | Set restored; older backup imports. | `tst_settings_backup::menuSetsRoundTrip` |
| mc_reset | Save a menu set, run the startup profile reset. | Menu set files removed. | `tst_preferences_reset::resetClearsMenuSets` |
| mc_ws_capture | Create a menu-capturing workspace with an unchanged set active. | The workspace records the set. | `tst_menu_customization::workspaceCapturesMenuSet` |
| mc_ws_capture_modified | Create a menu-capturing workspace with edited menus. | A set named after the workspace is saved, active and recorded. | `tst_menu_customization::captureSavesEditedMenus` |
| mc_ws_switch | Switch away, reset menus, switch back. | The captured set applies. | `tst_menu_customization::switchingWorkspaceAppliesMenuSet` |
| mc_ws_missing | Delete the captured set, switch to the workspace. | Defaults apply; a status message names the set. | `tst_menu_customization::missingCapturedMenuSetFallsBack` |
| mc_essentials | Hide Copy through a set, choose Window > Workspace > Essentials. | Copy visible; Photoshop Defaults active. | `tst_menu_customization::essentialsRestoresDefaultMenus` |
| kss_ws_dialog | Invoke New Workspace. | Name field and enabled Keyboard Shortcuts and Menus checkboxes. | `tst_shortcut_sets::newWorkspaceDialogOffersCapture` |
| kss_ws_capture | Create a capturing workspace with a saved unchanged set active. | Workspace records the set name. | `tst_shortcut_sets::workspaceCapturesActiveSet` |
| kss_ws_capture_modified | Create a capturing workspace with edited live bindings. | Set named after the workspace saved and active. | `tst_shortcut_sets::capturingModifiedShortcutsSavesWorkspaceSet` |
| kss_ws_replace | Capture modified bindings in a workspace whose name matches another set; answer No, then Yes. | No keeps the set and saves "<name> shortcuts"; Yes replaces it. | `tst_shortcut_sets::captureAsksBeforeReplacingSet` |
| kss_ws_name_limit | Capture with a 64-character name whose generated names are taken. | Name ends " shortcuts 2" and is at most 64 characters. | `tst_shortcut_sets::captureKeepsGeneratedNamesWithinLimit` |
| kss_ws_save_failed | Capture while the shortcuts directory is unwritable. | Status message, no set recorded or active. | `tst_shortcut_sets::captureSaveFailureIsReported` |
| kss_ws_switch | Switch away and back to the capturing workspace. | Captured set applied. | `tst_shortcut_sets::switchingWorkspaceAppliesCapturedSet` |
| kss_ws_missing | Delete the captured set file, switch to the workspace. | Defaults apply and a status message names the set. | `tst_shortcut_sets::missingCapturedSetFallsBack` |
| kss_ws_store | Save and load a capturing and a plain workspace. | Only the first has a captured set. | `tst_shortcut_sets::workspaceStoreKeepsCapturedSet` |
| Menu colour legibility | Colour several items in each colour under the dark and light themes, open the menus. | Labels stay legible over every tint. | manual: legibility of tinted rows against each theme is a visual judgement |
| Show All in the real menu bar | Hide an item, click its menu in the menu bar under a real window manager, choose Show All Menu Items. | The menu reopens under its title with the item shown. | manual: the reopened popup's placement against the menu bar needs a real window manager |
