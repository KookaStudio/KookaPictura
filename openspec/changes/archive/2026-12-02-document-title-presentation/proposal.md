## Why

The active layer appears in document window headers but not in document tabs, and a fixed width truncates tabs even when space remains. The smoke screenshots require a complete document description and natural desktop application identity (#498).

## What Changes

Use the document name, zoom, selected layer anchor, color mode and depth together in document tabs and window titles, with the existing dirty marker. Keep the active tab unelided at its intrinsic width; elide inactive tabs only when space requires it, preserving close buttons, full tooltips, accessibility and overflow navigation. Publish Pictura's application identity and document title through Qt's native metadata; desktop shells control thumbnail appearance and wrapping. Preserve loading, untitled, empty-selection, proof and watermark behavior.

## Capabilities

### Modified Capabilities
- `ui/active-layer-title`: Synchronize the document description across tabs, window headers and native metadata, and adapt tab rendering to actual space.

### New Capabilities

None.

## Impact

Document labels, the document tab bar, main/floating/tiled window metadata, and Qt Test cases. No changes to unrelated tab bars or desktop shell thumbnails.
