# Proposal

## Why

The status-bar notification banner shows warnings such as "Embedded ICC profile
… preserved". Several of these are shown with no timeout, so the banner never
clears on its own. While it is shown it hides the magnification, size, backend,
view-options and tool-hint readouts, and only the next message replaces it.
Users have no way to dismiss it (#1768).

## What Changes

- Paint a close (×) control at the right end of every status-message banner.
- A left click on the control clears the message, which brings the readouts
  back. A click elsewhere on the banner does nothing.
- Messages shown with a timeout still expire as before. The keyboard is not
  bound, so Esc keeps its tool meanings.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `ui/application-shell`: adds the requirement that a status message banner can
  be closed.

## Impact

- Changes `crates/pictura-app/cpp/notification_status_bar.{h,cpp}` and the Qt
  Test `tst_notification_status_bar`.
- No engine, bridge, document-format, or dependency changes.
