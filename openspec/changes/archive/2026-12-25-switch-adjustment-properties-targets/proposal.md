## Why

Properties hides both header buttons on adjustment layers, so users cannot reach an attached mask from the adjustment controls (#1672).

## What Changes

- Offer keyboard-accessible adjustment, layer mask and vector mask buttons for the targets present.
- Follow Layers thumbnail clicks and layer changes. Reuse the mask editors and finish pending adjustment edits when switching pages.

## Capabilities

### New Capabilities

- `ui/adjustment-properties-targets` covers navigation between adjustment content and attached masks.

### Modified Capabilities

None.

## Impact

Qt Properties and Layers panels, their host connections, Qt tests and coverage trackers. No new dependencies or engine changes.
