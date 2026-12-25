# Test plan

This proposal defines behavior for a future runtime change. All coverage below is deferred to that change under the regression coverage tasks.

| Scenario | Steps | Expected | Coverage |
| --- | --- | --- | --- |
| `telemetry_disabled` | Start without consent, then repeat with stored consent and the process override set. Emit a catalogued event. | Neither case queues an event or calls the recording transport. | Deferred to runtime implementation |
| `telemetry_withdrawn` | Enable consent, queue an event, withdraw consent, then try to record and flush. | Pending events are deleted and later recording and transmission stop. | Deferred to runtime implementation |
| `telemetry_inspection` | Queue an event from the approved allowlist. Inspect its payload through the same model the UI uses. | The displayed values equal the queued values. The event has no user-content fields. | Deferred to runtime implementation |
| `telemetry_no_destination` | Exercise recording and flush with a transport spy and no approved destination. | No telemetry network request is attempted. | Deferred to runtime implementation |
| `telemetry_local_to_remote` | Queue a local-only event, approve and disclose a destination, and attempt a flush. Grant remote consent, collect another event, and flush again. | No network request occurs before remote consent. Only the event collected under that consent can upload. | Deferred to runtime implementation |
| `telemetry_remote_scope_changes` | Queue an event under remote consent, then change the disclosed purpose or destination. Attempt a flush before and after fresh consent for the new scope. | The new scope makes no request before fresh consent and never receives the previously queued event. | Deferred to runtime implementation |
