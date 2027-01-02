## Why

#1791 tracks missing Blend If editing on pass-through groups and documents with CMYK or Lab layers. Existing restrictions block both preview and explicit replacement of opaque ranges.

## What Changes

Enable the existing split sliders for these targets. Evaluate document channels on the CPU and gate pass-through results while retaining child access to the backdrop. Preserve all unrelated ranges and the existing opaque data safeguards.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `ui/blend-if-controls` expands editing and preview to the remaining layered modes and groups.

## Impact

Layer Style Qt controls, Rust bridge, CPU compositor, tests and coverage trackers. PSD layout and GPU fallback stay unchanged.
