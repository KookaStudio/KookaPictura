| Scenario | Steps | Expected | Coverage |
| --- | --- | --- | --- |
| Tab and boundary drops | Resolve overlapping targets, reorder, merge and split tabs | Overlay, rail and edge precedence and correct destination order | `tst_panel_layout::tabDrops`, `tst_panel_layout::dropPrecedence`, `tst_panel_layout::stripTargets` |
| Floating groups | Detach then reinsert | Same tabs and no float | `tst_panel_layout::floatingGroups` |
| Column adoption | Insert, transfer and remove | Side and order retained | `tst_panel_layout::adoptColumn` |
| Iconic transition | Toggle rail twice | Normal width restored | `tst_panel_layout::iconicWidth`, `tst_panels_parity::compactStripChrome` |
| Layout round trip | Read and write mixed layout with legacy widths, Tools and footer | Same JSON fields | `tst_panel_layout::roundTrip`, `tst_panel_layout::legacyColumns` |
