## Why

In the promoted #1003 build, selecting Cutout changed the small Smart Object Gallery preview. The same action left a 1600×1200 Smart Object at 21.9% unchanged because the over-budget branch displayed only ready current-image pixels.

## What Changes

- Apply the selected visible Gallery stack to a bounded ready-pixel preview when those pixels represent the eligible active Smart Object.
- Identify this preview as approximate. Keep the current-image notice when the ready pixels cannot stand in for the target.
- Keep the existing staging, re-edit, thumbnail and commit behavior.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `imaging/smart-filter-previews` adds interactive approximation after staging declines a large Gallery request and defines when the current-image status is required.

## Impact

Filter Gallery's Rust bridge, the Gallery pane and the normal-menu Qt regression. The fallback uses the existing display cache and Smart Filter kernels.
