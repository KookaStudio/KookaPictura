# Test plan

| Scenario | Steps | Expected | Coverage |
| --- | --- | --- | --- |
| `telemetry_disabled` | Start without consent, then repeat with stored consent and the process override set. Emit a catalogued event. | Neither case queues an event or calls the recording transport. | `pictura-app::telemetry_requires_consent_and_honors_override` |
| `telemetry_withdrawn` | Enable consent, queue an event, withdraw consent, then try to record and flush. | Pending events are deleted and later recording and transmission stop. | `pictura-app::telemetry_withdrawal_purges_pending_events` |
| `telemetry_inspection` | Queue an event from the approved allowlist. Inspect its payload through the same model the UI uses. | The displayed values equal the queued values. The event has no user-content fields. | `pictura-app::telemetry_inspection_matches_allowlisted_payload` |
| `telemetry_no_destination` | Exercise recording and flush with a transport spy and no approved destination. | No telemetry network request is attempted. | `pictura-app::telemetry_without_approved_destination_never_sends` |
