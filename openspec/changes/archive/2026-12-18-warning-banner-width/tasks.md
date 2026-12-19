# Tasks

## 1. Tests

- [x] 1.1 Add `tst_notification_status_bar::bannerHugsShortMessage` and `tst_notification_status_bar::bannerClampsLongMessage`.
- [x] 1.2 Keep the existing `tst_notification_status_bar` cases green.
- [x] 1.3 Assert the fitting banner width leaves the full text advance unelided.

## 2. Implementation

- [x] 2.1 Size `NotificationStatusBar::messageRect()` to the message text plus padding and close control, clamped to the available footer width.
- [x] 2.2 Reserve the 2 px right inset so a fitting message is not elided.

## 3. Verification

- [x] 3.1 Build the shell and run `tst_notification_status_bar`.
- [x] 3.2 Run `openspec validate --all --strict`, the file-size/guard checks, and `check-test-plan.py`.
- [x] 3.3 Archive the change.
