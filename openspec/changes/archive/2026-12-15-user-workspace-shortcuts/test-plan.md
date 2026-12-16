# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `wsc_command_added` | Create workspace Alpha. | Registry lists `window.workspace.<id>` labelled Alpha under Window > Workspace; menu shows it once, before the first separator. | `tst_workspace_shortcuts::creatingWorkspaceAddsCommand` |
| `wsc_command_runs` | Essentials active; dispatch Alpha's command. | Alpha active and checked. | `tst_workspace_shortcuts::commandSwitchesWorkspace` |
| `wsc_command_removed` | Create Alpha, switch to Essentials, delete Alpha. | Command gone from registry and menu. | `tst_workspace_shortcuts::deletingWorkspaceRemovesCommand` |
| `wsc_command_restart` | Create Alpha, relaunch the frame. | Same id and label in the registry. | `tst_workspace_shortcuts::commandExistsAfterRestart` |
| `wsr_rename` | Rename Alpha to Gamma. | Gamma at Alpha's menu position, Alpha gone, command id unchanged. | `tst_workspace_shortcuts::renameKeepsPositionAndId` |
| `wsr_active` | Alpha active; rename to Gamma. | Gamma active and checked, switcher shows Gamma, Reset reads `Reset Gamma`. | `tst_workspace_shortcuts::renamingActiveWorkspaceUpdatesChrome` |
| `wsr_refused` | Rename Alpha to "", "Painting", and Beta's name. | Each refused; Alpha keeps its name. | `tst_workspace_shortcuts::invalidRenameIsRefused` |
| `wsr_unavailable` | Fresh store; then create Alpha. | Rename disabled, then enabled. | `tst_workspace_shortcuts::renameNeedsUserWorkspace` |
| `wsr_restart` | Rename Alpha to Gamma, relaunch. | Gamma listed with Alpha's layout; Alpha absent. | `tst_workspace_shortcuts::renameSurvivesRestart` |
| The menu has three separated sections | Create Alpha, open the menu. | Two separators: workspaces / actions / Keyboard Shortcuts & Menus…. | `tst_workspaces::workspaceMenuSections`, `tst_workspaces::menuSectionsAreExact` |
| A new user workspace joins the workspace section | Create Alpha. | Alpha after the presets, before New Workspace…. | `tst_workspaces::workspaceMenuSections`, `tst_workspaces::menuSectionsAreExact` |
| `wsr_menu_section` | Open the menu. | Rename Workspace… after Delete Workspace…, before Keyboard Shortcuts & Menus…. | `tst_workspaces::menuSectionsAreExact` |
| `kss_user_ws_listed` | Create Alpha, open Keyboard Shortcuts. | Alpha row under Window > Workspace. | `tst_workspace_shortcuts::shortcutsDialogListsUserWorkspace` |
| `kss_user_ws_shortcut` | Bind Ctrl+Shift+F8 to Alpha in the dialog, switch to Essentials, press it. | Alpha active. | `tst_workspace_shortcuts::userWorkspaceTakesShortcut` |
| `kss_user_ws_persisted` | Bind, relaunch, press. | Binding held; Alpha active. | `tst_workspace_shortcuts::bindingSurvivesRelaunch` |
| `kss_user_ws_rename` | Bind, rename to Gamma, relaunch, press. | Gamma holds the binding and becomes active. | `tst_workspace_shortcuts::bindingFollowsRename` |
| `kss_user_ws_set` | Bind and Save Set As; choose Defaults; choose the set. | Unbound under Defaults, bound under the set. | `tst_workspace_shortcuts::shortcutSetCarriesBinding` |
| `kss_user_ws_delete_live` | Bind, switch away, delete Alpha. | No command holds the key; session overrides lack the id. | `tst_workspace_shortcuts::deleteFreesLiveBinding` |
| `kss_user_ws_delete_sets` | Two sets bind Alpha + File > New, a third does not mention Alpha; delete Alpha. | First two lose Alpha, keep File > New; third file byte-identical. | `tst_workspace_shortcuts::deleteScrubsSavedShortcutSets` |
| `kss_user_ws_delete_reuse` | Bind Alpha, save in a set, delete; create Beta with the same id; load the set. | Beta unbound live and after loading the set. | `tst_workspace_shortcuts::reusedIdStartsUnbound` |
| `mc_user_ws_listed` | Create Alpha, open the Menus tab. | Alpha row under Window > Workspace. | `tst_workspace_shortcuts::menusTabListsUserWorkspace` |
| `mc_user_ws_hidden` | Hide Alpha's row, accept, relaunch. | Menu has no Alpha item before and after relaunch. | `tst_workspace_shortcuts::hiddenUserWorkspaceLeavesMenu` |
| `mc_user_ws_delete` | Saved menu set colours Alpha and hides File > New; delete Alpha. | File lacks Alpha, still hides File > New; live customization lacks Alpha. | `tst_workspace_shortcuts::deleteScrubsMenuSets` |
| Rename catalogue row | Generate the command catalogue. | `window.workspace.rename` row after Delete with label Rename Workspace…. | `pictura-script::golden_catalogue_matches_the_captured_table` |
| Rename dialogs look right | Run Window > Workspace > Rename Workspace… in the real app. | Chooser, then a name field prefilled with the current name; layout matches the Delete chooser. | manual: dialog appearance and real window-manager focus are not observable offscreen |
