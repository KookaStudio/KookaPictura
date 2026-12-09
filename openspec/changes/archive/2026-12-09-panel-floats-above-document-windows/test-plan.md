# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `fp_float_above_documents` | Float the Tools column, float a document, activate another document, then re-activate the float | The floating Tools overlay is raised after the document float and stays above it | `tst_document_float::panelFloatsStayAboveDocumentWindows` |
| `dtw_float_below_panels` | Same setup: floating Tools column and a floated, active document | The document float is raised below the floating Tools overlay | `tst_document_float::panelFloatsStayAboveDocumentWindows` |
| Visual stacking on a real window manager | On X11, float the Tools column, float an image, click the image, then click it again | The Tools overlay remains visually above the floating image | manual: offscreen CTest has no window manager, so native stacking cannot be observed; the test proves the raise request, the WM proves the result |

## Verification record

- Built `tst_driver_document` and `tst_driver_shell` with Ninja.
- `tst_document_float` (4 shards): passed.
- `tst_document_float::panelFloatsStayAboveDocumentWindows`: passed.
- `tst_document_windows`, `tst_document_arrange`, `tst_floating_workspaces`,
  `tst_workspaces`, `tst_panels_parity`, `tst_screen_modes`,
  `tst_toolbar_shape`: passed.
- `python3 scripts/check-test-plan.py`, `openspec validate --all --strict`,
  `scripts/check-file-size.sh`, and `scripts/check-milestone-names.py`: passed.
