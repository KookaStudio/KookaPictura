# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `qc_split_lr` | Start a Left/Right comparison on a document whose before and after differ | Pixels left of the divider are before, right are after, and the divider starts at half the canvas width | `tst_quick_compare::leftRightSplit` |
| `qc_split_tb` | Choose Top/Bottom Split View | Pixels above the divider are before and below are after | `tst_quick_compare::topBottomSplit` |
| `qc_divider_drag` | Drag the divider to a quarter of the canvas width | The before side ends at the new position, the document and history are unchanged | `tst_quick_compare::dividerDrag` |
| `qc_divider_bounds` | Fit a document with canvas margin, drag the divider past each of its four edges in both split modes | The divider pins to the document edge and the whole document shows the side the divider leaves visible | `tst_quick_compare::dividerClampsToDocumentBounds` |
| `qc_divider_chrome` | Zoom out so the document sits inside the canvas, sample a row above it at the divider column, then drag from that margin | No line pixel appears above the document and the margin drag pans instead of moving the divider | `tst_quick_compare::dividerChromeStaysInsideDocument` |
| `qc_divider_rotated` | Resize to a non-square document, fit, turn Rotate View 90°, drag the divider past both horizontal edges | The divider pins to the rotated document's widget-space edges | `tst_quick_compare::dividerClampsWithRotatedView` |
| `qc_divider_pan` | Zoom and pan during a split comparison | The divider keeps its widget position | `tst_quick_compare::dividerStaysWhilePanning` |
| `qc_single_toggle` | Choose Single View, click, then use the "…" menu row | Before is labelled and shown, the click shows After, and the row flips back | `tst_quick_compare::singleViewFlips` |
| `qc_mode_sync` | Change the mode in the floating bar, then in the options bar | Both bars show the same mode | `tst_quick_compare::barsStayInSync` |
| `qc_mode_remembered` | End a Top/Bottom comparison and enter it again | It opens in Top/Bottom Split View | `tst_quick_compare::windowRemembersMode` |
