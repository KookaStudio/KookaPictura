| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| Insert a tab | Open the icon rail flyout and drop a docked tab on the bar and body | Marker, ordered insertion, source removal and active tab in open flyout | `tst_panel_drag_release::flyoutDrop` |
| Merge a group | Drop a docked group on the bar and body | Group inserted in order, source removed and active tab shown | `tst_panel_drag_release::flyoutDrop` |
| Cancel a pending drop | Send Escape while hovering the flyout | No marker, drag or membership change | `tst_panel_drag_release::flyoutDrop` |
| Tear off from the flyout | Release an inserted tab outside | Separate float owns the tab | `tst_panel_drag_release::flyoutDrop` |
| Move the last tab | Drag a dynamic column's only tab across the canvas into a flyout, then repeat with Escape | The emptied column disappears only on commit. The flyout remains attached to the active icon and hosts the same group | `tst_panel_drag_release::flyoutDrop` |
