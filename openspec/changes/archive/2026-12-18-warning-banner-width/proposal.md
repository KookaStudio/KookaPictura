# Proposal

## Why

The status-bar info/warning banner paints its yellow pill across the full footer
width even for a short message, so a notice such as "Converted from 16-bit to
8-bit for editing; saved at 16-bit" leaves a long empty stretch of yellow to the
right of its text (#1381).

## What Changes

- Size the status-bar message banner to its message text plus the close control
  and the existing padding, instead of the full footer width.
- Keep the banner clamped to the available footer width and elide messages that
  do not fit, as before.

## Capabilities

### Modified Capabilities

- `ui/application-shell`: the temporary status message banner hugs its text.

## Impact

- Changes `crates/pictura-app/cpp/notification_status_bar.cpp` and adds Qt Test
  cases to `tst_notification_status_bar`.
- No engine, bridge, document-format, or dependency changes.
