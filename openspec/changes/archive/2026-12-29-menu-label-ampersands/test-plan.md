# Test Plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `mcl_catalogue` | Build the menu bar and read the action text of every catalogue command with `&` in its name. | All nine are found, and each text has `&&` where the name has `&`. | `tst_menu_registrar::menusShowAmpersands` |
| `mcl_translated` | Switch to each bundled language and read the same actions. | Each text is the escaped translation; the Arabic and Hebrew ones contain `&&`. | `tst_menu_registrar::translatedMenusShowAmpersands` |
| `mcl_dynamic` | Insert a command named `R&D`, rename it to `Q&A`, then give it a provider that returns `A & B`. Refresh twice after each step. | The text is `R&&D`, `Q&&A` and `A && B`. | `tst_menu_registrar::dynamicLabelsAreEscapedOnce` |
| `mcl_new_window` | Open a document named `R&D.png`. | The entry text is `New Window For R&&D.png`. | `tst_document_arrange::newWindowLabelFollowsActive` |
| `mcl_detached` | Create a panel action for Units & Rulers and apply its state twice. | The text is `Units && Rulers` each time. | `tst_menu_registrar::panelActionsShowAmpersands` |
| `mcl_lists` | Look up Units & Rulers in the search index, the Keyboard Shortcuts tab and the Menus tab. | Each lists `Units & Rulers`. | `tst_menu_registrar::commandListsShowPlainNames` |
| `mcl_panel_rows` | Read the texts of the three panel menus. | They contain `Black && White…`, `Bevel && Emboss…` and `Save Black && White Preset`. | `tst_adjustments_panel::layersPanelAdjustmentMenuFollowsCatalogue`, `tst_layers_effects::rowMenuListsLayerStyleCommands`, `tst_command_tree::layerAdjustmentMenu` |
| `mcl_user_named` | List a recent file named `R&D.psd` and open File > Open Recent. | The entry text is `R&&D.psd`. | `tst_start_screen::openRecentMenuShowsAmpersands` |
| `mcl_switcher` | Create and activate a workspace named `R&D`. | The switcher text is `R&&D`. | `tst_workspaces::optionsBarSwitcherShowsActive` |
