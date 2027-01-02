## Why

#838 reported that restoring History from Window or Help Search left only its icon visible. Workspace restoration (#928) now reveals the panel, but the Search test exercises an expanded column and misses this regression.

## What Changes

- Specify explicit reveal from both entry points in an icon rail.
- Exercise the History action and the Search outline against the actual panel widget.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `ui/panel-column` — cover explicit reveal in an icon rail.

## Impact

Qt Test coverage and feature trackers only. The existing shared reveal path handles both commands.
