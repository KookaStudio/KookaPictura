## Why

The document window title omits the active layer name required by the application-frame contract (#498).

## What Changes

Show the active layer name alongside the document name, keeping existing proof and application title information. Refresh it as the active document, layer selection, or layer name changes; omit the layer portion when no layer is active.

## Capabilities

### New Capabilities
- `ui/active-layer-title`: The active document's selected layer is reflected in the window title.

### Modified Capabilities

None.

## Impact

The Qt main window, floating and tiled document titles, layer-name lookup and refresh wiring, and Qt Test coverage. Tab labels retain their existing content.
