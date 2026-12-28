## Why

Clicking a tiled source while Match Color samples the target can change the active document and discard the adjustment on OK (#575).

## What Changes

Limit the dialog sampler's input to its active canvas and cover a tiled source click through the menu command.

## Capabilities

### Modified Capabilities

- `imaging/image-adjustments` adds a tiled Match Color sampling requirement.

## Impact

Qt dialog input filtering and the Match Color Qt Test suite.
