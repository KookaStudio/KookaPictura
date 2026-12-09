# Test plan

One row per spec scenario. Coverage names the automated test, or
`manual: <reason>` when it cannot be automated. The suites run under the
offscreen platform in CI; the macOS branches of `tst_icon_assets` and
`tst_native_menu_bar` take their `Q_OS_MACOS` arm when built on a Mac.

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `cursor_standard_shapes` | Request all explicitly mapped standard shapes, the hidden shape, and a native shape outside the app map (offscreen) | Library artwork, hidden stays hidden, unmapped stays native | `tst_icon_assets::standardCursorShapesResolveFromLibrary` |
| `cursor_macos_system_shapes` | Ask `usesPlatformCursor` for the system shapes and move/wait/busy on `cocoa`, `xcb`, `offscreen` | System shapes native only on cocoa; move/wait/busy never | `tst_icon_assets::macStandardShapesUseSystemCursors` |
| `cursor_hotspot_platform_units` | Render the fixture glyph at DPR 2 with hotspot (9,2) | Hotspot (9,2) on macOS, (18,4) elsewhere; `hotspotPixel` (18,4) | `tst_icon_assets::cursorHotspotUsesPlatformUnits` |
| `menu_corner_buttons_home` | Build the frame; find the theme button | In-window bar: its corner widget; native bar: child of the Options bar | `tst_native_menu_bar::cornerButtonsHaveAHome` |
| `options_bar_trailing_widget` | Give the Options bar a probe button as trailing widget | Probe visible in the bar, its right edge left of the switcher | `tst_native_menu_bar::trailingWidgetSitsLeftOfSwitcher` |
| `menu_icons_template` | Read Help > About's action icon | Mask on macOS, not elsewhere | `tst_native_menu_bar::menuIconsAreTemplatesOnMac` |
| `floating_toolbar_no_key` | Float the Tools panel by a grip drag; read its window flags and, under cocoa, the NSWindow's `canBecomeKeyWindow` | macOS: refuses focus and cannot become key; elsewhere unchanged | `tst_toolbar_shape::floatingToolbarFixedAndNotKey` |
| `native_menu_ui_size_rows` | Build the frame; read the Window menu, the readout and Enlarge actions; under cocoa trigger Enlarge and emit `aboutToShow` | Cocoa: no stepper row, readout visible with the new size, Enlarge in the menu; elsewhere the stepper row and both hidden from the menu | `tst_native_menu_bar::uiSizeUsesNativeRowsOnMac` |
| `toolbar_ui_scale_refit` | Dock the 1-column toolbar, set UI size 80%; float it, set 125% then 80%; save and relaunch | Docked pane narrows to its hint; float width within 4 px of the grid's hint at both sizes; the relaunched float within 4 px of its column | `tst_toolbar_shape::uiScaleRefitsToolbar` |
| `floating_toolbar_fixed_size` | Float the Tools panel by a grip drag; read its size limits and, under cocoa, the NSWindow style mask | Minimum equals maximum; not resizable | `tst_toolbar_shape::floatingToolbarFixedAndNotKey` |
| `platform_class_fonts` | Set UI size 100% then 75%; read `QApplication::font(class)` and the Properties W label | Bundled family at the app pixel size for each class; label at that size | `tst_ui_scale::platformClassFontsFollowScale` |
| `floating_panel_tabs_scale` | Tear off the Color panel; set 75% | Float tab font = app px − 2; every tab wider than its label | `tst_ui_scale::floatingPanelTabsFollowScale` |
| `detached_group_tabs_scale` | Show a standalone Properties group at 100%; set 75% and apply the bundled font | Tab font = app px − 2 at both sizes; tab wider than "Properties" | `tst_ui_scale::detachedGroupTabsFollowScale` |
| `menu_corner_icons_scale` | Read the theme button's icon size at 100%; set 150% | 16 px, then `Theme::scaled(16)`, in either host | `tst_ui_scale::frameChromeFollowsScale` |
| `panel_drag_release_elsewhere` | Float History; drag it by its header over the canvas; send the release to the main window | Drag inactive; float still shown; opacity 1.0 | `tst_panel_drag_release::releaseElsewhereEndsTheDrag` |
| `panel_menu_preset_manager_deferred` | Run `swatches.manager` on the Swatches panel twice; a timer rejects each Preset Manager it finds and notes whether the call was still running | Opened twice; never inside the call | `tst_swatches_panel::presetManagerOpensAfterTheMenu` |
| `blocked_click_raises_dialog` | Open Preset Manager from the Swatches panel; raise and activate the frame; click the frame's central widget | Frame was active; after the click the Preset Manager is the active window | `tst_swatches_panel::blockedFrameClickRaisesPresetManager` |
| `properties_fields_hug_labels` | Show the Pixel Layer page at 420 px wide | W and X fields at their size-hint widths | `tst_ui_scale::propertiesFieldsHugTheirLabels` |
| `workspace_switcher_full_name` | Switch from Painting to a new long-named workspace | Switcher wider, at least the name's advance plus the chevron | `tst_workspaces::optionsBarSwitcherShowsActive` |

Reviewer checklist (owner's Mac, Retina, light system appearance):

- menu icons visible in the system menu;
- theme, Discord, GitHub buttons left of the workspace switcher;
- "Essentials" not elided;
- text box handles resize instead of rotate;
- the Layers panel hand is the system pointing hand;
- after choosing a tool in the floating toolbar, hovering a transform handle shows the resize arrows;
- the Window menu shows "UI Size: N%" with Enlarge / Decrease / Reset rows, and N is the new size when the menu is reopened;
- a floating toolbar has no empty strip after a relaunch at 75%, and its edges cannot be dragged;
- floating panel tabs (History, Properties) show full names at 75%;
- Swatches > Preset Manager > Load > Cancel, close the manager, then open the Swatches menu again: the manager stays in front after Cancel, and the menu opens once it is closed (the native file panel cannot be driven from Qt Test);
- Properties text shrinks with the UI size and W / H / X / Y boxes sit next to their labels;
- the workspace switcher and the theme/link buttons sit at the Options bar's right end without overlapping.
