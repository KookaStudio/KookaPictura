# Bound Smart Filter mask stroke work

## Why

Painting a Smart Filter mask prepares whole-layer sources for dirty-region draws and expands retained coverage as the brush moves. This makes small dabs slow on large objects.

## What Changes

Share tiled brush coverage during the stroke and merge it into retained storage once at commit. Present only the dirty region using the cached filtered result.

## Capabilities

### Modified Capabilities

- `imaging/smart-filter-apply` covers region-sized live mask stroke updates.

## Impact

Shared mask stroke presentation and CPU and GPU Smart Filter compositing.
