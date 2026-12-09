# Proposal: panel-floats-above-document-windows

## Why

Issue #1783 reports that on Linux the floating Tools panel disappears behind a
floating document window. A floating document window is a normal top-level
`Qt::Window`; a torn-off Tools column is a `Qt::Tool` top-level overlay. Once the
document float is active it is raised above the panel. Photoshop keeps its
palettes above document windows.

`DocumentRegistry::raiseDocumentFloat` already raises panel overlays after a
document float, but it returns early for top-level floats, and the frame's
`raisePanelOverlays` hook only raises in-frame child overlays. So top-level panel
floats are never re-raised above an active document float.

## What Changes

- Raising or activating a floating document window raises the application's
  floating panel overlays after it, so the panels stay above the document.
- The frame's `raisePanelOverlays` hook raises top-level `PanelFloat` windows as
  well as in-frame child overlays.
- A Qt Test case observes the floating Tools column being raised when a floating
  document is activated.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `ui/panel-column`: adds "Floating panels stay above document windows".
- `document/document-windows`: adds "Floating document windows stay below the
  panel overlays".

## Impact

- `crates/pictura-app/cpp/frame.cpp`: the overlay-raise hook covers top-level
  panel floats.
- `crates/pictura-app/cpp/document_registry_windows.cpp`: a document-float raise
  raises the panel overlays for top-level floats too.
- `crates/pictura-app/cpp/panels/panel_column.h`, `panels/panel_float.cpp`: a
  `PanelFloat` raise probe for the test.
- `crates/pictura-app/cpp/tests/tst_document_float.cpp`: the regression test.
- No new dependencies.
