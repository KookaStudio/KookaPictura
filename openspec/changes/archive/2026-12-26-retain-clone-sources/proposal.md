## Why

PR #2022 exposed local source loss after History restore, selection-dependent All Layers sampling and a suffix sizing regression in the Clone Source controls.

## What Changes

Retain local samples across in-place restores, allow external composite sampling without a single layer, and use consistent suffix metrics.

## Capabilities

### Modified Capabilities

- `tools/clone-stamp-tool` clarifies local restore and external sample selection.

## Impact

Document session, paint bridge, overlay, stamp handler and shared numeric field. No dependencies.
