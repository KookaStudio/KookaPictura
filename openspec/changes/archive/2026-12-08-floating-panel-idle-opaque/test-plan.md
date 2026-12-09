# Test Plan — floating-panel-idle-opaque

| Scenario | Steps | Expected | Coverage |
| --- | --- | --- | --- |
| `pc_float_idle_opaque` | Create a top-level `PanelFloat`, dim, undim; force in-window hosting and repeat | No effect idle; top-level window opacity 0.6 then 1.0; in-window effect 0.6 while dimmed, none after | `tst_toolbar_shape::floatingPanelDimsWithoutIdleEffect` |
| `pc_float_hover_opaque` | On a Mac, float the Tools panel over the canvas and move the pointer over its tools | The whole panel stays opaque | manual: the see-through result is macOS layer compositing, which the offscreen platform and `QWidget::grab()` do not reproduce; the cause it depends on (no idle effect) is covered by `tst_toolbar_shape::floatingPanelDimsWithoutIdleEffect` |

## Manual checks

- [ ] On a Mac, float the Tools panel over the canvas and hover over its tools:
  the panel stays opaque.
