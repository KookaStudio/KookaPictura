| Scenario | Steps | Expected | Coverage |
| --- | --- | --- | --- |
| pc_flyout_bottom | Drag bottom and side then reopen | Each drag changes one dimension and reopening resets the size | `tst_flyout_resize::edgeDrags` |
| pc_flyout_corner | Drag the inner corner on both rails | Diagonal pointer and fixed opposite corner | `tst_flyout_resize::cornerDrags` |
| pc_flyout_row_bounds | Drag a floating row flyout to both extremes in both hosts | Bounds and minimum enforced, row restored | `tst_flyout_resize::floatingRowBounds` |
