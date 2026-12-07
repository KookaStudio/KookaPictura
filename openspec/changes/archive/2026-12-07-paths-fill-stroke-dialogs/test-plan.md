# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `menu_states` | Open the panel menu with a selection and only the Work Path selected, no subpath selected. | Save/Delete/Make Work Path/Make Selection/Fill/Stroke enabled; Duplicate, Fill Subpath, Stroke Subpath and Clipping Path disabled. | `tst_paths_panel_menu::menuFollowsPanelState` |
| `menu_subpath_states` | Select one subpath with Path Selection; open the panel menu. | Fill Subpath… and Stroke Subpath… enabled. | `tst_paths_panel_menu::subpathRowsFollowToolSelection` |
| `menu_new_path` | New Path… from the menu, name "Outline". | Saved path "Outline", active. | `tst_paths_panel_menu::menuNewPathAsksForName` |
| `fill_dialog_ok` | Black layer, square Work Path; Fill Path…, Contents White, OK. | Inside white, outside black; newest state "Fill Path". | `tst_paths_panel_menu::fillPathDialogOk` |
| `fill_dialog_cancel` | Open Fill Path…, Cancel. | History count and pixels unchanged. | `tst_paths_panel_menu::fillPathDialogCancel` |
| `fill_alt_click` | Alt-click Fill, 50% Gray, OK; Undo; plain click Fill. | Dialog opens on Alt-click; plain click fills gray with no dialog. | `tst_paths_panel_menu::fillButtonAltClick` |
| `fill_antialias` | Rasterize a triangle with Anti-alias on and off. | On: some 0 < v < 255; off: only 0 and 255. | `pictura-app::fill_coverage_antialias_off_is_hard` |
| `fill_feather` | Square 20-80 at feather 5. | Edge pixel between centre and outside; 10 px outside still 0. | `pictura-app::fill_coverage_feather_softens_the_edge` |
| `fill_subpath` | Two disjoint squares, list only the second. | Coverage only inside the second. | `pictura-app::fill_coverage_keeps_only_listed_subpaths` |
| `fill_subpath_menu` | Path Selection selects the second square; Fill Subpath…, OK. | Only the second square filled; newest state "Fill Subpath". | `tst_paths_panel_menu::fillSubpathFromMenu` |
| `stroke_dialog_ok` | White layer, two squares; Stroke Path… with Pencil, OK. | Both outlines painted, inside white, history +1 "Stroke Path". | `tst_paths_panel_menu::strokePathDialogOk` |
| `stroke_dialog_cancel` | Open Stroke Path…, Cancel. | History count and pixels unchanged. | `tst_paths_panel_menu::strokePathDialogCancel` |
| `stroke_alt_click` | Red layer; Alt-click Stroke, Eraser, OK; Undo; plain click Stroke. | Dialog opens; plain click erases along the path without a dialog. | `tst_paths_panel_menu::strokeButtonAltClick` |
| `stroke_every_tool` | Textured layer, Clone Stamp source set; stroke a square with each listed tool. | Each tool changes pixels and adds exactly one "Stroke Path" state. | `tst_paths_panel_menu::strokeWithEveryTool` |
| `stroke_runs` | Closed 100 px square into runs. | One run, steps ≤ 2 px, ends at the start. | `pictura-app::stroke_runs_resample_and_close` |
| `stroke_pressure` | Open 100 px line, Simulate Pressure on and off. | On: ends 0, middle 1; off: all 1. | `pictura-app::stroke_runs_simulate_pressure_tapers` |
| `stroke_subpath_runs` | Three subpaths, list only the third. | One run, on the third subpath. | `pictura-app::stroke_runs_keep_only_listed_subpaths` |
| `stroke_subpath_menu` | Path Selection selects the second square; Stroke Subpath… with Pencil. | Only the second outline painted; newest state "Stroke Subpath". | `tst_paths_panel_menu::strokeSubpathFromMenu` |
| One state per group | Open a history group, record two edits, close it. | One state under the group's label; an empty group records none. | `pictura-app::history_group_records_one_state` |
| `fill_history_edit` | White layer filled black, then Edit > Fill with History. | Layer white again; newest state "Fill"; History is enabled in the dialog. | `tst_paths_panel_menu::editFillFromHistory` |
| `fill_history_path` | White layer filled black, then Fill Path with History on a square. | Square white, outside black. | `tst_paths_panel_menu::fillPathFromHistory` |
| Simulated pressure look | Stroke a curved path with Brush (Size: Pen Pressure) and Simulate Pressure; compare with CS6. | A comparable taper at both ends. | manual: CS6's pressure curve is undocumented; the match is a visual judgement against a CS6 install |
