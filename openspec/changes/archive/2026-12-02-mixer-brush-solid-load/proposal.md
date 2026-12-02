# Proposal

## Why

Alt-click currently loads only one colour, so a sampled brush cannot retain the colour variation described by the Mixer Brush contract. The missing Load Solid Colors Only control gives the user no choice between uniform and varying sampled loads.

## What Changes

- Add a default-off Load Solid Colors Only option to the Current Brush Load menu.
- Load a tip-sized sampled area on Alt-click: use a uniform representative colour when enabled and retain spatial colour variation when disabled, for ordinary and bristle tips.
- Keep existing load, clean, carry, undo and Sample All Layers pickup behaviour, and cover the latter as a regression (#911).
- Add Mixer digit shortcuts for Wet, Flow and Mix and the quick 00 reset; preserve unrelated shortcut and text-entry behavior.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `tools/mixer-brush-tool`: sampled load and the solid-only control, replacing the flat-load limitation.
- `tools/bristle-brushes`: seed bristle reservoirs from the sampled load.

## Impact

Mixer options and menu, canvas sampling and the paint engine's load representation and bridge; Qt and Rust tests. No new dependencies. The sampled-load algorithm is an approximation, not verified Adobe parity.
