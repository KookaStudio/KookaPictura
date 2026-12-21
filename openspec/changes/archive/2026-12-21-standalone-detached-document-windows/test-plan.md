# Test Plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `dtw_float_standalone_header` | Create two documents, drag the second tab out of the document tab bar, and inspect the new floating window. | One standalone floating window exists with no visible tab strip, the application icon and document title in its header, and minimize/maximize/close controls. | `tst_document_float_chrome::detachedWindowIsStandalone` |
| `dtw_float_header_label` | Modify the active document in a floating window. | The header label ends with the modified marker. | `tst_document_float::floatHeaderShowsMarker` |
| `dtw_float_hosting` | Float a document with in-frame hosting forced and with platform hosting. | The first is a child overlay and the second a top-level window with the application icon. | `tst_document_float::floatHostingFollowsPlatform` |
| `dtw_float_toplevel_wayland` | Force the Wayland window drag and drag the float header onto the tab strip. | The float is a top-level window and docks into the strip. | `tst_document_float::floatTopLevelUnderWayland` |
| `dtw_float_tabs` | Open a second document while a float is active. | The second document joins the float and becomes active. | `tst_document_float_chrome::newImageOpensAsTabInActiveFloat` |
| `dtw_float_macos_level` | Float a document on macOS with platform hosting. | The float is a normal-level child of the frame window. | manual: needs macOS Cocoa window-level inspection; covered by the platform-gated `tst_document_float::floatOnMacosIsNormalLevelChild` when run on macOS |
| `dtw_float_macos_dialog` | Open Layer Style over a macOS float. | The dialog appears above the floating window. | manual: needs a macOS window server to observe dialog stacking |
| `dtw_float_macos_reactivate` | Switch away from and back to Pictura with a macOS float. | The frame and float are both shown. | manual: needs a macOS window server to observe app deactivation |
| `dtw_float_close` | Click the header close control of an unmodified document's only float. | The float and document close and the empty workspace shows. | `tst_document_float::floatCloseClosesDocument` |
| `dtw_float_status_zoom` | Commit a zoom percentage in one float footer and change the same canvas zoom elsewhere. | Only that window's zoom changes and its footer follows. | `tst_document_float_chrome::statusZoomFollowsAndDrivesTheWindow` |
| `dtw_float_status_doc_sizes` | Choose Document Sizes in a floating window's footer menu. | The readout shows `Doc: <used>/<limit>`. | `tst_document_float_chrome::statusShowsDocumentSizes` |
| `dtw_float_readout_default` | Float a document and inspect its footer. | The zoom field, separator, and `<width> px x <height> px (<ppi> ppi)` readout are shown. | `tst_document_float_chrome::floatReadoutDefaultsAndSwitches` |
| `dtw_float_readout_menu` | Open the float footer menu. | All document readouts appear in order and the active one is checked. | `tst_document_float_chrome::floatReadoutMenuEntries` |
| `dtw_float_readout_switch` | Choose Document Sizes and then Layer Count from the float footer menu. | The footer shows the chosen readout and only its menu entry is checked. | `tst_document_float_chrome::floatReadoutDefaultsAndSwitches` |
| `dtw_float_readout_sync` | Resize a floated document and add a layer with Layer Count shown. | The footer readout updates with the new dimensions and layer count. | `tst_document_float_chrome::floatReadoutFollowsDocument` |
| `dtw_float_redock_standalone` | Double-click the standalone float header to dock it. | The float is gone and the document is back in the tab strip. | `tst_document_float_chrome::floatRedocksAsTab` |
| `dtw_float_single_no_tabs` | Float a single document. | The tab strip is hidden and the header names the document. | `tst_document_float_chrome::singleDocumentFloatHasNoTabs` |
| `dtw_float_multi_tabs` | Add a second document to the float, then close it. | Two tabs show, then the tab strip hides again. | `tst_document_float_chrome::secondDocumentShowsFloatTabs` |
| View options popup | Activate the main status bar's options control. | A popup lists the readouts and the chosen readout is displayed. | `tst_document_float_chrome::mainStatusReadoutMenuEntries` |
| `las_status_readout_menu` | Open the main status bar's options menu. | The full readout list appears in order with the active entry checked. | `tst_document_float_chrome::mainStatusReadoutMenuEntries` |
| `las_status_readout_dimensions` | Choose Document Dimensions in the main status bar. | The status label shows width, height, and the document's PPI. | `tst_document_float_chrome::mainStatusReadoutMenuEntries` |
| Magnification and size shown | Open a document in the main window. | The status bar shows the zoom and selected readout. | `tst_document_windows::openAddsTab` |
| `las_status_empty` | Show the main window with no documents. | The footer readouts and hints are hidden. | `tst_smoke::statusBarChromeAndZoom` |
| `las_status_no_grip` | Show the main status bar. | No corner size grip is enabled and the bar uses left padding. | `tst_smoke::statusBarChromeAndZoom` |
| `las_status_action` | Begin a Skew transform session. | The status bar shows `Skew in progress` until the session ends. | `tst_smoke::statusBarChromeAndZoom` |
