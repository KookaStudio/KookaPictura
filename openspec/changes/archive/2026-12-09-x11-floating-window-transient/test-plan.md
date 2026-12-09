# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `dtw_float_x11_transient` | Float a document under the xcb platform plugin and wait for its window to be exposed | The native window's `WM_TRANSIENT_FOR` is the application frame's window | `tst_document_float::floatOnX11IsTransientForTheFrame` |
| The float stays above the frame | On X11, float a document, click the main window, then click the floating Tools panel | The floating image stays above the main window and the panel stays above the image | manual: offscreen CTest has no window manager; the test proves the hint, the WM proves the visible stacking |

## Verification record

- Built `tst_driver_document` and `tst_driver_shell` with Ninja.
- `tst_document_float` (4 shards, offscreen): passed.
- `tst_document_float::floatOnX11IsTransientForTheFrame` under Xvfb with the
  xcb plugin: passed (the property is the frame's window).
- `tst_document_windows`, `tst_document_arrange`, `tst_floating_workspaces`,
  `tst_workspaces`, `tst_panels_parity`, `tst_screen_modes`,
  `tst_toolbar_shape`: passed.
- `python3 scripts/check-test-plan.py`, `openspec validate --all --strict`: passed.
