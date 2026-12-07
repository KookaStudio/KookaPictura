# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `mwp_rect` | Trace the rectangle selection (10, 20)-(60, 50) at tolerance 2. | One closed subpath, four corner anchors at the rectangle's corners, no handles. | `pictura-select::rectangle_keeps_four_exact_corners` |
| `mwp_curve` | Trace a disc of radius 40 at tolerance 2. | One closed subpath, ≤ 16 anchors, some with handles; every outline point within 3 px of the path. | `pictura-select::disc_becomes_a_few_smooth_curves`, `pictura-core::fit_closed_follows_a_circle_within_tolerance` |
| `mwp_tolerance` | Trace the same disc at tolerance 0.5 and 10. | Tolerance 10 has no more anchors. | `pictura-select::higher_tolerance_gives_no_more_anchors` |
| `mwp_hole` | Trace a ring (radius 40 minus 20); take the path's nonzero coverage. | Two subpaths; ring covered, centre not. | `pictura-select::ring_hole_stays_open` |
| `mwp_command` | Select a rectangle; click Make Work Path. | Active Work Path row, no selection, newest state "Make Work Path". | `tst_paths_panel_menu::makeWorkPathButton` |
| `mwp_undo` | Draw a Work Path, select a rectangle, Make Work Path, Undo. | Old Work Path and the selection are back. | `tst_paths_panel_menu::makeWorkPathUndo` |
| `mwp_no_selection` | No selection. | Button disabled; command returns false; history unchanged. | `tst_paths_panel_menu::makeWorkPathNeedsSelection` |
| `mwp_dialog` | Open the dialog, set 6.5, OK; open again. | First shows 2.0; Work Path made; second shows 6.5. | `tst_paths_panel_menu::makeWorkPathDialog` |
| `menu_states` | Open the panel menu with a selection and only the Work Path selected. | Save/Delete/Make Work Path/Make Selection/Fill/Stroke enabled; Duplicate and Clipping Path disabled. | `tst_paths_panel_menu::menuFollowsPanelState` |
| `menu_new_path` | New Path… from the menu, name "Outline". | Saved path "Outline", active. | `tst_paths_panel_menu::menuNewPathAsksForName`, `tst_paths_panel_menu::nameDialogAcceptsReturn` |
| `thumb_sizes` | Panel Options: None, then Large. | None: no icons; Large: icon height 48. | `tst_paths_panel_menu::thumbnailSizes` |
| `thumb_persist` | Set Small; create a new Paths panel. | Session holds 1; new panel's icon height 16. | `tst_paths_panel_menu::thumbnailSizePersists` |
| `clip_designate` | Designate "Outline" at flatness 8; Undo. | Designated at 8, row bold, state "Clipping Path"; Undo clears it. | `tst_paths_panel_menu::clippingPathDesignates` |
| `clip_flatness_range` | Flatness 0.1 → OK; clear → OK. | First refused, dialog open; second designates with blank flatness. | `tst_paths_panel_menu::clippingPathFlatnessRange` |
| `clip_rename_delete` | Rename the designated path to "Cutout"; delete it. | "Cutout" designated; then nothing. | `tst_paths_panel_menu::clippingPathFollowsRenameAndDelete` |
| `clip_disabled` | Only a Work Path in the document; open the menu. | Clipping Path… disabled. | `tst_paths_panel_menu::menuFollowsPanelState` |
| `clip_psd_roundtrip` | Write/read PSD with "Outline" at 2.5, then blank. | Same designation read back each time. | `pictura-codec::clipping_designation_round_trips` |
| `clip_resource_layout` | Designate "Cut" at 1.5; write; clear and write. | 2999 data `03 C u t 00 01 80 00 00 01`; cleared removes 2999, path resources stay. | `pictura-codec::clipping_resource_bytes` |
| `clip_eps_flatness` | Save EPS with flatness 8, then blank. | `8 setflat` before the clip; none when blank. | `pictura-codec::eps_clipping_path_flatness` |
| psd-tools reads the written paths | Write a 200×100 document with a Work Path and two saved paths; read with psd-tools. | Same resources, names and anchors. | `pictura-codec::psd_tools_reads_the_written_work_and_saved_paths` |
| Round trip and verbatim re-emission | Round-trip paths; re-emit an unchanged section; delete every path. | Paths within quantization; identical bytes; path resources dropped, others kept. | `pictura-codec::work_and_saved_paths_survive_a_psd_round_trip`, `pictura-codec::unchanged_paths_keep_the_section_bytes`, `pictura-codec::deleting_every_path_drops_the_resources_but_keeps_others` |
| Traced path quality | Make Work Path on varied selections (lasso, text, magic wand) at tolerances 0.5, 2, 10 and compare with CS6. | Anchor count and smoothness are similar to CS6's. | manual: CS6's fitter is closed; similarity is a visual judgement against a CS6 install |
