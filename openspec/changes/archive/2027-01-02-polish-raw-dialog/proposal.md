## Why

#473 calls for direct manipulation and reusable edits across Pictura Raw. Lens hue endpoints are read-only and the Presets panel only applies built-ins.

## What Changes

- Make lens endpoints editable and indicate slider state and extent.
- Expose panel defaults, reset to opening settings, file presets, Fit and explicit comparison state.
- Keep existing eleven tabs, Basic ramp colours and processing behavior.

## Capabilities

### New Capabilities

### Modified Capabilities

- `ui/pictura-raw-dialog` adds controls to existing panels and preview.

## Impact

Qt dialog and Qt Test only, plus the feature trackers. No engine, codec or dependency change.
