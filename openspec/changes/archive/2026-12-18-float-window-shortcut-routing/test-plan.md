# Test plan

"Unclaimed" steps send `ShortcutOverride` and then `KeyPress` to the floating
window's canvas with `QCoreApplication::sendEvent`, as Qt does when the float
is the active window and no shortcut map entry matches; they do not depend on
which window the offscreen platform reports active.

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `dtw_float_route_tool` | One top-level float; Move tool; send unclaimed `B`. | The override is accepted; the active tool is Brush. | `tst_document_float_keys::toolLetterRoutesFromActiveFloat` |
| `dtw_float_route_menu` | A tabbed and a floating document, the float's active; spy on Select All; send unclaimed `Ctrl+A`. | The override is accepted; one trigger; only the float's document has a selection. | `tst_document_float_keys::menuShortcutRoutesFromActiveFloat` |
| `dtw_float_route_frame_shortcut` | One top-level float; Brush tool; send unclaimed `]`. | The override is accepted; the brush size grew. | `tst_document_float_keys::frameShortcutRoutesFromActiveFloat` |
| `dtw_float_route_app_once` | A floating document with one edit; send `ShortcutOverride` for `Ctrl+Z` to its canvas, then `QTest::keyClick` `Ctrl+Z`. | The override is not accepted; the history index fell by exactly one. | `tst_document_float_keys::undoFiresOnceFromFloat` |
| `dtw_float_route_once` | Tabbed and floating documents; spy on Select All; `QTest::keyClick` `Ctrl+A` on the float's canvas; Deselect; activate the tab; `Ctrl+A` on the tab's canvas. | One trigger each; the float's document is selected first, then the tabbed document. | `tst_document_float_keys::shortcutFiresOnceFromEitherWindow` |
| `dtw_float_route_two_floats` | Three documents, two floated top-level; activate the second float's document; send unclaimed `Ctrl+A` to its canvas. | Only that document has a selection. | `tst_document_float_keys::twoFloatsRouteToTheirDocument` |
| `dtw_float_route_claimed` | A `QLineEdit` child of a float's canvas has focus; Move tool; `QTest::keyClick` `B` on it. | The line edit reads `b`; the tool stays Move. | `tst_document_float_keys::claimedKeyStaysWithWidget` |
| `dtw_float_route_focus_key` | A top-level float; focus its minimize button; `QTest::keyClick` `Tab` on the button, then again. | Panels hidden after the first press and shown after the second; focus stays on the button. | `tst_document_float_keys::tabHidesPanelsFromFocusedButton` |
| `dtw_float_route_focus_moved` | A frame `QShortcut` on `Ctrl+Alt+Shift+F12` focuses a frame `QLineEdit`; send its override to a float's canvas, then the spontaneous press to the field; release; press again. | Fired once; the field saw no press; after the release the second press reaches it. | `tst_document_float_keys::pressFollowingFocusOutIsSwallowed` |
| `dtw_float_route_scope` | A shown, non-modal dialog parented to the main window holds a window-context action on `Ctrl+Alt+Shift+F12`; send unclaimed `Ctrl+Alt+Shift+F12` to a float's canvas. | The override is not accepted; the action did not fire. | `tst_document_float_keys::dialogActionsAreNotFired` |
| `dtw_float_route_ambiguous` | Add two main-window `QShortcut`s on `Ctrl+Alt+Shift+F11`; send it unclaimed to a float's canvas. | The override is accepted; neither shortcut fired. | `tst_document_float_keys::ambiguousKeyFiresNothing` |
| Manual: real desktop | On X11 and Wayland: tear a tab out, click into the float, press `B`, `Ctrl+A`, `]`, `Ctrl+Z`; click the main window, press `Ctrl+A`. | Each acts once on the focused window's document. | manual: needs a real window manager to move activation between top-level windows; offscreen keeps the main window active |
