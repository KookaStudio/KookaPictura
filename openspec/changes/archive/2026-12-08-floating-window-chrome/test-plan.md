# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `dtw_float_minimize_taskbar` | Float a document in a top-level window, click the header's minimize control, then activate the document from the Window menu. | The window is minimized to the taskbar; activating the document restores it. | `tst_document_float_chrome::minimizeSendsToTaskbar` |
| `dtw_float_maximize_screen` | Float a document in a top-level window, click the header's maximize control, then click it again. | While maximized the window's global geometry equals the screen's available area; the second click returns the previous geometry. | `tst_document_float_chrome::maximizeFillsScreenAndRestores` |
| `dtw_float_tabs` | Float a document, then create a new document and open a file while the float is active. | Both new documents become tabs in the float, the tab strip behind it is unchanged, and the created document becomes active. | `tst_document_float_chrome::newImageOpensAsTabInActiveFloat`, `tst_document_float_chrome::openedFileJoinsActiveFloat` |
| `dtw_float_status_zoom` | Float two windows of one document at different zooms; type `50` in one float's zoom field and press Return; then zoom that window from another control. | The committed value changes only that window's zoom; the field follows the later zoom change and the other window keeps its zoom. | `tst_document_float_chrome::statusZoomFollowsAndDrivesTheWindow` |
| `dtw_float_status_doc_sizes` | Float a document and read its status bar. | The readout starts with `Doc: ` and contains a `/` between two sizes. | `tst_document_float_chrome::statusShowsDocumentSizes` |
| `dtw_float_hosting` | Float with in-frame hosting forced, then with the platform's hosting. | Child overlay first; a top-level window with the application icon second. | `tst_document_float::floatHostingFollowsPlatform`, `tst_document_float_chrome::floatIsItsOwnWindow` |
| `dtw_float_header_label` | Modify the active document in a float. | The header shows the label and the modified marker. | `tst_document_float::floatHeaderShowsMarker` |
| `dtw_float_toplevel_wayland` | Float under the forced window-drag platform. | The window is top-level and a header drag docks it on the strip. | `tst_document_float::floatTopLevelUnderWayland` |
| `dtw_float_close` | Close the only floating window through its header close control. | The float and the document close. | `tst_document_float::floatCloseClosesDocument` |

## Verification record

- `cmake --build build --target tst_driver_document pictura`: passed.
- `tst_document_float_chrome`: 9 cases passed (the planned cases plus the
  lifecycle hooks).
- `tst_document_float`, `tst_document_windows`, `tst_document_arrange`,
  `tst_document_navigate`, `tst_screen_modes`, `tst_loading_tab`,
  `tst_active_layer_title`, `tst_workspaces`, `tst_floating_workspaces`,
  `tst_info_panel`, `tst_theme_apply`, and `tst_icon_assets`: passed.
- `openspec validate --all --strict`, `check-icon-provenance.py`,
  `check-parity.py`, `check-file-size.sh`, `guard.sh`, and
  `check-test-plan.py`: passed.
