# Tasks

## 1. Product decision

- [ ] 1.1 Choose local-only diagnostics, an approved remote service, or deferral.
- [ ] 1.2 If proceeding, confirm the event allowlist, queue limits, retention, and consent and inspection experience. If remote submission is approved, document the operator and destination before enabling it.

## 2. Regression coverage

- [ ] 2.1 Write `pictura-app::telemetry_requires_consent_and_honors_override` and `pictura-app::telemetry_withdrawal_purges_pending_events`.
- [ ] 2.2 Write `pictura-app::telemetry_inspection_matches_allowlisted_payload` and `pictura-app::telemetry_without_approved_destination_never_sends`.

## 3. Implementation and delivery

- [ ] 3.1 Implement only the approved scope and verify the consent, override, queue, and transport behavior.
- [ ] 3.2 Run the approved verification, update the coverage trackers, and archive this change before merge.
