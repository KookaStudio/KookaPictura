# Proposal

## Why

Swatches already use the shared preset store and ACO/ASE codecs. The panel still cannot rename its colors or switch layouts, and replacing swatches from the panel offers no save-first decision. This change completes #605 using the existing library and persistence paths.

## What Changes

- Add Text Only, Small and Large Thumbnail, and Small and Large List displays, with the selected mode remembered across launches.
- Rename a swatch from its double-click or context action while preserving its underlying color data and preset identity.
- Complete ACO and ASE library workflows from the Swatches panel. Offer Save, Discard, or Cancel before replacing the current list. Export Save Swatches as ACO and Save Swatches For Exchange as ASE.
- Keep named files in the standard swatch library folder discoverable from the panel and keep the Reset replace/append choice.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `ui/color-swatches-panel` adds layout, rename, and library operations.

## Impact

Swatches panel grid and menu, durable session preferences, and the shared Preset Manager import/export path. Existing codecs and preset payloads are reused.
