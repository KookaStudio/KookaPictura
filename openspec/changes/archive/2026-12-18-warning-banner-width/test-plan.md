# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `las_status_message_banner_hugs_text` | Show a short status message in a 600 px bar, then show a longer one. | The short banner is left-aligned at 6 px, narrower than half the bar, its text rect equals the full text advance (not elided), it contains the close control, and the longer message widens it. | `tst_notification_status_bar::bannerHugsShortMessage` |
| `las_status_message_banner_clamps` | Show a message wider than a 240 px bar. | The banner spans exactly the available width (240 − 12 − 6 px) and still contains the close control; the text is wider than the banner and is elided. | `tst_notification_status_bar::bannerClampsLongMessage` |

## Verification record

- `cmake --build build --target tst_driver_shell`: passed.
- `tst_notification_status_bar`: 9 cases passed, the two new ones included.
- GUI walkthrough under cocoa caught a banner narrower than the precise text advance, eliding fitting messages; fixed by rounding the fractional advance up and asserting no elision in `bannerHugsShortMessage`.
- `openspec validate warning-banner-width --strict`: passed. `python3 scripts/check-test-plan.py`: passed.
