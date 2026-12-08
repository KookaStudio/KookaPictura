# Tasks

## 1. Tests

- [x] 1.1 Add `tst_notification_status_bar::closeControlDismissesPersistentMessage` and `tst_notification_status_bar::clickBesideCloseControlKeepsMessage`.
- [x] 1.2 Keep the existing `tst_notification_status_bar` cases green.

## 2. Implementation

- [x] 2.1 Add `NotificationStatusBar::closeRect()`, paint the × control, and elide the message text before it.
- [x] 2.2 Clear the message on a left press inside `closeRect()`; show a pointing-hand cursor and a "Close" tooltip over it.

## 3. Verification

- [x] 3.1 Build the shell and run `tst_notification_status_bar`.
- [x] 3.2 Run `openspec validate --all --strict`, the file-size/guard checks, and `check-test-plan.py`.
- [x] 3.3 Archive the change.
