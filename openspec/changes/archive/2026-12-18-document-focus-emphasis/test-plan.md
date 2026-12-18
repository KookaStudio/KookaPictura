# Test plan

The suite hosts floats as in-frame child overlays, so activation is driven
through the registry, not the platform. Header weight is read from the title
label's polished font; the tab strips are checked through their `documentFocus`
property and `paintTabAsSelected`, because a style sheet's per-tab font is not
readable from a widget.

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `dtw_focus_tab` | Two documents, float the second; activate the first. | Strip `documentFocus` true; float title weight Normal. | `tst_document_float_chrome::tabbedDocumentHasFocus` |
| `dtw_focus_float` | Same setup; activate the floating document. | Float title weight Bold; strip `documentFocus` false; the strip's current tab paints unselected. | `tst_document_float_chrome::floatingDocumentHasFocus` |
| `dtw_focus_cycle` | Tabbed + floating; send `Ctrl+Tab` from the active canvas. | The emphasis moves to the other document and back; the strip's font is unchanged (no repolish). | `tst_document_float_chrome::cyclingMovesFocusEmphasis` |
| `dtw_focus_dock` | Float the active document, then Consolidate All to Tabs. | Strip `documentFocus` true. | `tst_document_float_chrome::dockingKeepsFocusEmphasis` |
| `dtw_focus_close` | Tabbed + floating, float active; close the floating document. | Document 0 active; strip `documentFocus` true; its current tab paints selected. | `tst_document_float_chrome::closingFloatFocusesRemainingTab` |
| `dtw_focus_tile` | Three documents, Tile; activate pane 2 by pressing its header. | Pane 2 title Bold; others Normal. | `tst_document_float_chrome::tileHeadersFollowFocus` |
| `dtw_focus_theme` | Read the application style sheet. | It holds the `:!selected` rules of both tab bars and the unfocused-title rule. | `tst_document_float_chrome::themeGreysUnfocusedLabels` |
| `dtw_float_single_no_tabs` | Float one document. | Float tab strip hidden; the header names the document (`Untitled-…`, same as the window title). | `tst_document_float_chrome::singleDocumentFloatHasNoTabs` |
| `dtw_float_multi_tabs` | Float a document, open a second while it is active, close one. | Strip visible with 2 tabs, then hidden. | `tst_document_float_chrome::secondDocumentShowsFloatTabs` |
| Manual: look | Light and dark themes: tab two documents and float one; click between them and press `Ctrl+Tab`. | The focused label reads bold and bright, the rest greyed; tab widths do not clip the bold text. | manual: legibility and clipping are visual judgements |
