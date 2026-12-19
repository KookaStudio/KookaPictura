# Opt-in telemetry

## Why

Pictura needs a reviewable privacy contract before it can collect optional product diagnostics. Issue #644 also tracks a process-level override that takes precedence over consent.

## What Changes

This draft records proposed safeguards and the decisions needed before implementation. The release choices are local-only diagnostics, an approved remote service, or deferral.

- Keep telemetry off by default and honor `KOOKA_PICTURA_NO_TELEMETRY=1` regardless of stored consent.
- Use an explicit allowlist of content-free events and fields. Give users a way to inspect pending data and clear it by withdrawing consent.
- Require separate opt-in for the disclosed remote purpose and approved destination. Keep previously queued events outside that consent scope ineligible for upload.
- Decide who owns and operates any upload service, what its retention policy is, and what users see before consenting. Keep crash-report upload under a separate explicit choice.

## Capabilities

### New Capabilities

- `ui/telemetry-consent` covers optional diagnostic consent, payload inspection, and the environment override.

## Impact

A future implementation may touch app startup, Preferences, and local state. A remote sender depends on an approved service and disclosures. This draft contains planning files only and leaves the roadmap item open.
