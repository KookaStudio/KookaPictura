# Test plan

One row per spec scenario. Coverage names the automated test. The suite runs
under the offscreen platform in CI, so the macOS arm of `tst_icon_assets` runs
only when it is built on a Mac.

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `cursor_macos_one_x` | Ask `cursorPixelRatio` for ratios 2 and 1; on macOS request `cursor.crosshair` | macOS: 1 for both, crosshair pixmap 32×32 at ratio 1; elsewhere: the given ratio | `tst_icon_assets::macCursorsRenderAtOneX` |
