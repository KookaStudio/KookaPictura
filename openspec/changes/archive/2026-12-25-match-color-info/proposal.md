# Proposal

## Why

Match Color blocks the normal pointer route while its dialog is open. Users need to inspect the result at a pixel as they adjust the transfer (#575).

## What Changes

- Give the target canvas a temporary eyedropper and route samples to Info.
- Refresh the readout when the preview changes and restore ordinary tool handling on exit.

## Capabilities

### New Capabilities

### Modified Capabilities

- `imaging/image-adjustments` gains a separate requirement for Match Color canvas feedback.

## Impact

The Qt adjustment command, dialog and Match Color Qt Test suite change. The existing pixel transfer, history and file formats remain intact.
