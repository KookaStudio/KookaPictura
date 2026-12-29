## Why

The Match Color dialog in #575 separates the destination from its controls and gives no visual indication of the image supplying statistics.

## What Changes

Recreate the reference grouping, show the target identity and current source thumbnail, and reflect selection availability. Preserve the sampler, live preview, statistics format and adjustment math.

## Capabilities

### Modified Capabilities

- `imaging/image-adjustments` gains Match Color layout and source feedback requirements.

## Impact

Qt Match Color dialog and its Qt Test suite.
