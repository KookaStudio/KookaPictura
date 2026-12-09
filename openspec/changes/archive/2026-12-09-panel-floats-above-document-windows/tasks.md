# Tasks

## Tests

- [x] Write the regression test in `tst_document_float` that raises the floating
  Tools column, floats and re-activates a document window, and checks the panel
  was raised after it.
- [x] Add the `PanelFloat` `ZOrderChange` raise probe the test reads.

## Implementation

- [x] Raise the panel overlays for top-level document floats in
  `DocumentRegistry::raiseDocumentFloat`.
- [x] Raise top-level `PanelFloat` windows in the frame's `raisePanelOverlays`
  hook.

## Spec and tracking

- [x] Update `ui/panel-column` and `document/document-windows` deltas.
- [x] Write `test-plan.md` for every scenario.

## Verification

- [x] Build and run `ctest --test-dir build -R '^tst_document_float$'`.
- [x] Run `python3 scripts/check-test-plan.py`.
- [x] Run `openspec validate --all --strict`.
- [x] Archive the change with `openspec archive`.
