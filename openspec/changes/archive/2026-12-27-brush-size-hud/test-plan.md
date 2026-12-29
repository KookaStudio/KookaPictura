# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `hud_round` | Drag a round Brush right and down, inspect the overlay, release | Footprint grows around the press, size and hardness sync on release, pixels and history unchanged | `tst_brush_outline::hudPreviewAndRelease` |
| `hud_fixed` | Drag Pencil, bristle, sampled, erodible and aliased tips, including past both size bounds | Diameter clamps and hardness stays fixed | `tst_brush_outline::hudFixedTips` |
| `hud_routes` | Cancel via Escape, focus loss and tool switch, release, Alt-click a white pixel, then plain right-click | Settings and history unchanged, no canvas release, white sampled, only plain click requests picker | `tst_brush_outline::hudRouting` |
| `hud_transform` | Rotate a zoomed canvas with pixel aspect correction and drag vertically after releasing Alt | The preview follows the transformed tip, only hardness changes and clamps to 0 and 100 | `tst_brush_outline::hudTransformedTip` |
| `hud_latch` | Drag near a canvas edge, release Alt, refresh the modifier cursor and move again, then release right. Also drag Pencil vertically | Only the anchored HUD is visible during the drag. The tooltip fits and tracks diameter, supported hardness and current opacity. Fixed hardness stays unchanged. Only right release publishes settings | `tst_brush_outline::hudAltRelease`, `tst_brush_outline::hudFixedTips` |
| `hud_lock` | Move repeatedly, release, then repeat and cancel. On a desktop drag farther than the canvas edge and release or cancel | The final outline resumes at the press. Motion continues at the edge and the system pointer stays anchored on supporting desktops | `tst_brush_outline::hudPointerLock`, manual: synthetic events cannot exercise a compositor lock or physical cursor warps |
