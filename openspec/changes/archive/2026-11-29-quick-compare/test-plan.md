# Test plan

The `tst_quick_compare` cases drive a real `PicturaMainWindow` offscreen, under
a scoped state home. Each case starts from a fresh 32×32 white RGB document
fitted to the window, with GPU compute off. Before/after pixels are read
from the rendered canvas (`ImageView::grab()`) at document-pixel centres, which
keeps samples off the pixel grid, so the check covers what the user sees. Rust tests use a
`PictureViewRust` built from a generated document.

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| qc_entry_toolbox | Click the `quickCompareButton` twice. | The canvas compares and the button is checked after the first click; both are cleared after the second. | `tst_quick_compare::toolboxButtonToggles` |
| qc_entry_menu | Trigger the `view.quickCompare` action. | The canvas compares; the action and the toolbox button are checked. | `tst_quick_compare::menuCommandSharesState` |
| qc_shortcut | Look up `view.quickCompare` in the command table and the shortcuts editor model. | The command is under View, checkable, has an empty shortcut, and is listed in the editor. | `tst_quick_compare::commandHasNoDefaultShortcut`, `pictura-script::golden_catalogue_matches_the_captured_table` |
| qc_no_document | Close every document. | The action and the button are disabled. | `tst_quick_compare::disabledWithoutDocument` |
| qc_footer_layout | Switch the toolbox to one column, then two; read the button geometry. | One column: Quick Mask y < Quick Compare y < Screen Mode y. Two columns: Quick Compare is below the pair. The button is slot-sized, and the content width equals the grid width. | `tst_quick_compare::footerLayoutBothColumnModes` |
| qc_baseline_open | Save a red-filled document to a temp PSD and open it; paint a blue layer; compare in Single View. | The before side samples red, and after flipping it samples blue. | `tst_quick_compare::baselineIsOpenedState` |
| qc_baseline_new | New white document, fill red, compare left/right. | The left samples white and the right samples red. | `tst_quick_compare::newDocumentBaseline` |
| qc_baseline_save | Fill red, save to a temp PSD, fill blue, compare. | The before side samples white (as opened), not red. | `tst_quick_compare::saveKeepsBaseline` |
| qc_baseline_reopen | Fill red, save, close, reopen, compare. | The before side samples red. | `tst_quick_compare::reopenTakesNewBaseline` |
| qc_baseline_history | Fill red, undo, redo, Clear History, compare. | The before side samples white. | `tst_quick_compare::historyLeavesBaseline` |
| qc_baseline_shared | Rust: install a document and compare the baseline layer's plane body pointer with the document's; then edit a layer and read the baseline crop. | The pointers are equal before the edit; after the edit the baseline crop still holds the original pixels. | `pictura-app::quick_compare_baseline_shares_until_edit`, `pictura-app::quick_compare_crop_is_opened_composite` |
| qc_split_lr | Fill red, compare. | The canvas pixel at 25% of the width samples white, the one at 75% samples red, and the divider fraction is 0.5. | `tst_quick_compare::leftRightSplit` |
| qc_split_tb | Choose Top/Bottom in the options-bar combo. | The pixel at 25% of the height samples white and the one at 75% samples red. | `tst_quick_compare::topBottomSplit` |
| qc_divider_drag | Press on the divider and drag to 25% of the width; release. | The divider fraction is 0.25; the pixel at 35% now samples red; the history count is unchanged. | `tst_quick_compare::dividerDrag` |
| qc_divider_pan | Zoom to 4×, pan by 40 px, and read the divider in widget space. | The divider's widget x is unchanged. | `tst_quick_compare::dividerStaysWhilePanning` |
| qc_single_toggle | Choose Single View; click the canvas; trigger the "…" Show row. | Before (white) with the label "Before"; then after (red) with "After"; then before again. | `tst_quick_compare::singleViewFlips` |
| qc_mode_sync | Change the floating combo, then the options-bar combo. | Each change shows in the other combo and in the canvas mode. | `tst_quick_compare::barsStayInSync` |
| qc_mode_remembered | Choose Top/Bottom, end, re-enter. | The mode is Top/Bottom. | `tst_quick_compare::windowRemembersMode` |
| qc_size_changed | Canvas Size the 32×32 document to 48×48 anchored top-left, extending in red; Single View before, at 4× zoom. | (8,8) samples the opened white; (40,40) samples the checkerboard and not the live canvas. | `tst_quick_compare::sizeChangeDrawsOriginalSize`, `pictura-app::quick_compare_crop_outside_baseline_is_null` |
| qc_no_edit | Pick Brush; enter; drag across the right half. | The view pans; the layer pixels and the history count are unchanged. | `tst_quick_compare::toolsGetNoCanvasInput` |
| qc_zoom_pan | Pick Zoom on the compare page; set 4×; click; Alt-click; click; pick Hand; drag. | Zoom ×2 about the pointer, then back; then the offset moves by the drag. | `tst_quick_compare::zoomAndHandWhileComparing` |
| qc_preserves_edits | After three edits, cycle all modes, drag the divider, flip Single View, end. | Composite bytes, layer count, selection, history count, current index and modified flag are all unchanged. | `tst_quick_compare::comparisonPreservesEdits` |
| qc_options_page | Enter, then end. | The current options page is the compare page (combo, Zoom, Hand, ✓), then the active tool's page again. | `tst_quick_compare::optionsBarComparePage` |
| qc_floating_bar | Enter; read the bar geometry; drag the grip 50 px up and far left. | The bar is visible, centred and near the bottom, with "Compare", a combo, "…" and Done; after the drag it has moved and stays inside the canvas. | `tst_quick_compare::floatingBarAnatomyAndGrip` |
| qc_more_menu | Read the Show action's enabled state in left/right mode and in Single View. | It is disabled, then enabled. | `tst_quick_compare::moreMenuFollowsMode` |
| qc_exit_controls | End by Done, by ✓, by Enter, and by Escape, re-entering between them. | Each ends the comparison and clears the button and action. | `tst_quick_compare::exitControls` |
| qc_exit_tool | Enter; pick Eraser through the controller. | The comparison ends, and the options bar shows the Eraser page. | `tst_quick_compare::pickingToolEnds` |
| qc_tool_resumes | End; Brush drag on the canvas. | The layer pixels change and the history gains one state. | `tst_quick_compare::toolInputResumesAfterExit` |
| qc_per_window | Open two documents; compare A; activate B; return to A. | B is not comparing and the button is unchecked; A is still comparing and the button is checked. | `tst_quick_compare::windowsCompareIndependently` |
| CC visual comparison | Put Kooka Pictura's Quick Compare side by side with Photoshop 28.0 on the same file: toolbox position, bar anatomy, divider look, Single View flip. | The listed layout matches the screenshot. Differences in the decisions marked "ours" in the design are recorded, not treated as defects. | manual: no licensed Photoshop 28.0 runtime is available to the automated runner |

## Verification results

- The CMake application and Qt suites build cleanly (aarch64, 2 jobs, memory-capped).
- `tst_quick_compare`: 30 passed, 0 failed, in two consecutive runs.
- Related Qt suites pass: `tst_command_tree`, `tst_keyboard_shortcuts`, `tst_canvas_context_menus`, `tst_hand_navigation`, `tst_quick_mask` (4 shards), `tst_quick_mask_regressions`, `tst_transform_options`, `tst_puppet_warp`, `tst_navigator_panel`, `tst_tool_options_persistence`.
- Rust: the 4 `quick_compare_*` tests, the bridge-source and verb-manifest drift tests, and the catalogue goldens pass. `clippy -D warnings` is clean for `pictura_app` and `pictura-script`.
- Intentional golden changes: `catalogue.tsv` and `const_names.tsv` each gain one `view.quickCompare` row; the catalogue size assertion moves from 699 to 700; `verb_manifest.tsv` gains the four `quick_compare_*` bridge functions.
- The CC visual comparison stays a manual reviewer check.
- Application self-test: 466 passed, 0 failed, 1 skipped.
- Changed assertion (explicit note): self-test check 442 (`floating_tools_toggle_resize`) compared the floating tools overlay with the column's size hint. That hint comes from the scroll host, and `PanelFloat::syncToContent` sizes the overlay from `toolsRequiredHeight()` instead. The extra two-column footer row makes the grid taller than the scroll-host hint (476 vs 453 offscreen), so the check now compares with `toolsRequiredHeight()`. It also requires the overlay to shrink from its one-column height; the "grid got shorter" condition is unchanged.
- PR review follow-up: the CI guards and tests rejected a new bridge file (the budget is 74, and a bridge file may hold only declarations) and a `frame.h` over its 760-line seam cap. The declarations moved into the `color_management` bridge, and the frame wiring moved into `QuickCompareUi`. After the move: the full `pictura_app` and `pictura-script` test suites (1287 tests), clippy, every CI guard except the host-dependent `build-caching`, the self-test (466/0/1), and the Qt suites all pass.
