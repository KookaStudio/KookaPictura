# Tasks

## 1. Product decision

- [ ] 1.1 Choose local-only diagnostics, an approved remote service, or deferral.
- [ ] 1.2 If proceeding, confirm the event allowlist, queue limits, retention, and consent and inspection experience. If remote submission is approved, document the operator and destination before enabling it.

## 2. Regression coverage for the future runtime change

- [ ] 2.1 Add automated coverage for missing consent, the process override, and withdrawal.
- [ ] 2.2 Add automated coverage for inspecting the allowlisted payload and withholding transmission without an approved destination.
- [ ] 2.3 Add automated coverage for enabling remote upload after local consent and changing the remote purpose or destination. Cover events already queued in both cases.

## 3. Implementation and delivery

- [ ] 3.1 Implement only the approved scope and verify the consent, override, queue, and transport behavior.
- [ ] 3.2 Run verification, update the coverage trackers, and archive the runtime change before it merges.
