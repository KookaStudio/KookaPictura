## Why

Open icon flyouts look like panel groups but a drop on one can tear off the payload or hit the dock behind it (#929).

## What Changes

Recognize open flyout groups during tab and group drags, show the insertion position, and keep the destination open. Let Escape cancel a pending drag.

## Capabilities

### New Capabilities

- `ui/icon-flyout-drops` covers inbound drops and cancellation.

### Modified Capabilities

None.

## Impact

Qt panel column hit testing, drag feedback, keyboard cancellation and Qt Test coverage. No layout format or dependency changes.
