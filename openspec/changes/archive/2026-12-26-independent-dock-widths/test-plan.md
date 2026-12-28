# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `dock_width_delta` | Grow each example column from a fresh layout and overshoot both limits | Only the owner and document exchange the bounded amount | `tst_panel_layout::dividerWidths` |
| `dock_width_hit` | Drag each edge through the shell window at Color and Properties on each side in LTR and RTL | Same grip and cursor at both heights, fixed siblings, exact pointer travel | `tst_panel_host::dividerDrag` |
| `dock_width_anchor` | Grow an outer dock while its inner rail flyout is open | No label change or gap | `tst_panel_host::railFlyoutTracksColumn` |
| `dock_width_restore` | Request a width below the content minimum, widen a rail, shrink the shell, serialize and reapply then grow | Intentional resizing stops at the minimum. Preferred widths and separate expanded width return | `tst_panel_host::preferredWidths` |
| `dock_width_scale` | Collapse at 200%, shrink to 100%, widen to 90 px, return to 200%, restore the layout and expand | The strip shrinks to 40 px without labels, then restores at 180 px with labels and retains its separate scaled normal width | `tst_ui_scale::iconicDockFollowsScale` |
