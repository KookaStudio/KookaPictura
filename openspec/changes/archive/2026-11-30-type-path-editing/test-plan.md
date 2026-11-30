# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `tpe_panel_row` | Commit on-path type, select it; then select a point type layer | `<name> Type Path` row for the on-path layer; none for point type | `tst_type_path_edit::pathsPanelListsTypePath` |
| `tpe_anchor_drag` | On-path type on a two-anchor path; Direct Selection drags the last anchor down; undo | One "Drag Anchor Point" state; path end moved; pixels changed; undo restores | `tst_type_path_edit::directSelectionDragsAnchor` |
| `tpe_handle_drag` | Direct Selection drags an anchor's out handle | One "Drag Direction Point" state; the handle moved | `tst_type_path_edit::directSelectionDragsHandle` |
| `tpe_path_drag` | Path Selection drags the type path 30 px right | One "Drag Path" state; every anchor 30 px right | `tst_type_path_edit::pathSelectionMovesPath` |
| `tpe_area_reflow` | Narrow an area type path to half its width | More lines; narrower layer rect | `pictura-render::type_path_edit_reflows_area` |
| `tpe_pen_ignores` | Select on-path type; click twice with the Pen | A Work Path is drawn; the type path is unchanged | `tst_type_path_edit::penIgnoresTypePath` |
| `tpe_form` | Edit to two components, one anchor, none; area type to an open path; then one open 3-anchor component | All refused except the last | `pictura-render::type_path_edit_keeps_its_form` |
| `tpe_dynamic_refit` | Lengthen a dynamic Arch path by moving its end anchor | Dynamic On Path, same position and direction; size is the new fit | `pictura-render::type_path_edit_refits_dynamic` |
| `tpe_dynamic_app` | Apply Circle; Direct Selection drags an anchor outward | One "Drag Anchor Point" state; On Path; stored size grew | `tst_type_path_edit::dynamicAnchorDragRefits` |
| `tpe_end_limit` | Lay the same text with no end marker and with the end at half the path | First: no overflow; second: glyphs stop before half, overflow at the marker | `pictura-render::path_layout_honours_end_marker` |
| `tpe_start_drag` | Path Selection drags the start marker 40 px along a horizontal path | One "Edit Type Layer" state; start +≈40; left edge moved right | `tst_type_path_edit::dragStartMarker` |
| `tpe_end_drag` | Direct Selection drags the end marker to the middle of the path | One "Edit Type Layer" state; end ≈ half the path length | `tst_type_path_edit::dragEndMarker` |
| `tpe_markers` | Ask for markers with start 20 and no end; move the start beyond the end | Start at 20 px, end at path end; moved start stops at the end | `pictura-render::type_path_markers_sit_on_the_path` |
| `tpe_flip_engine` | Lay text start 10 end 150 on a left-to-right path; flip; flip again | Flipped: right-to-left, other side, starts at old end point; second flip restores | `pictura-render::flip_reverses_and_swaps_markers` |
| `tpe_flip_drag` | Drag the start marker of plain on-path and of dynamic Arch across the path | One "Edit Type Layer" state each; plain reports flipped, dynamic reports Reverse Direction | `tst_type_path_edit::dragAcrossFlips` |
| `tpe_codec_roundtrip` | Write on-path type with start 20, end 120, flip; and plain on-path type; read back | First restores start/end/flip within 0.5 px; second has no end, no flip | `pictura-codec::type_path_end_and_flip_round_trip` |
| `tpe_psd_roundtrip` | Edit a dynamic Bow anchor, flip, set the end, write the PSD, read back | Edited anchors, On Path + Reverse, end marker, fitted size | `pictura-render::edited_type_path_survives_save_and_open` |
| `tpe_app_roundtrip` | Drag an anchor of on-path type, save as PSD, reopen | The reopened path has the dragged anchor | `tst_type_path_edit::editSaveReopen` |
| `dt_fit` | Unchanged from #1519 | Unchanged | `pictura-render::dynamic_fit_fills_path` |
| `dt_fit_typing` | Unchanged from #1519 | Unchanged | `tst_dynamic_text::typingRefitsSize` |
| `dt_size_locked` | Unchanged from #1519 | Unchanged | `tst_dynamic_text::characterSizeDisabled` |
| `dt_fit_markers` | Fit the same text with no end marker, and with start 50 end 150 on a 300 px path | Second advance within 1% of 100 px; size about a third of the first | `pictura-render::dynamic_fit_spans_markers` |
| Marker look and cursor | Select on-path type with Path Selection in light and dark themes, hover a marker | Start and end ticks are visible across the path; the end tick shows its circle | manual: offscreen suites check state, not appearance or cursor shape |
| Photoshop CS6/CC interop | Save flipped on-path type with a moved end marker, open it in Photoshop | Same side, direction and run between markers | manual: needs a licensed Photoshop; the `TextRange`/key `7` reading is undocumented |
| Live drag feel | Drag a marker of a long sentence on a large document | The text follows the pointer without visible lag | manual: responsiveness is not measured offscreen |
