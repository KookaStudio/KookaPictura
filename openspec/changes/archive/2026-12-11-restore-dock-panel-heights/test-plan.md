# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `dock_heights_restart` | Resize two stacked groups away from their defaults, save the session, rebuild the window | The groups restore the resized heights within 2 px | `tst_dock_panel_heights_restart::restartRestoresStackedPanelHeights` |
| `dock_heights_maximized` | Resize a group, maximize the window, save, rebuild maximized | The maximized heights restore within 2 px | `tst_dock_panel_heights_restart::maximizedRestartRestoresStackedPanelHeights` |
| `dock_heights_iconic` | Resize groups, switch the column to iconic, save, rebuild, expand to normal | The restored heights match the pre-iconic proportions | `tst_dock_panel_heights_restart::iconicRestartRestoresStackedPanelHeights` |
| `dock_heights_drag_save` | Drag a visible divider, wait past the 400 ms coalescing timer, load the session | The stored height matches the dragged group without an explicit save | `tst_dock_panel_heights_restart::dividerDragSchedulesSessionSave` |
