# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `las_status_message_close` | Open a document, show a status message with timeout 0, and left-click the centre of the banner's close control. | The message clears and every footer readout is visible again. | `tst_notification_status_bar::closeControlDismissesPersistentMessage` |
| `las_status_message_close_miss` | Show a status message and left-click the banner text, away from the close control. | The message is still shown. | `tst_notification_status_bar::clickBesideCloseControlKeepsMessage` |

## Verification record

- `cmake --build build --target tst_driver_shell pictura`: passed.
- `tst_notification_status_bar`: 5 cases passed, the two new ones included.
- `openspec validate status-banner-close --strict`: passed. `python3 scripts/check-test-plan.py`: passed.
