# Proposal

## Why

Dragging a divider can resize an adjacent rail and reveal its labels (#2028). The same edge can also reach the native splitter instead of the column grip.

## What Changes

Route each dock divider to its outer column. Transfer width directly to or from the canvas and preserve the user's chosen widths across temporary space limits and workspace restore.

## Capabilities

### Modified Capabilities

- `ui/panel-column` gains requirements for independent divider ownership and preferred widths.

## Impact

Qt panel host, layout snapshots and Qt Test. Older layouts retain their normal width and use the minimum strip width when no strip preference was saved.
