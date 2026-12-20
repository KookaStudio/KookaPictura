# Proposal

## Why

Issue #113 requests linked Smart Objects whose external source can be updated after reopening. The existing imported-link repair preserves previews and requires explicit file selection; it does not create links or refresh recorded sources.

## What Changes

- Convert an eligible embedded Smart Object to a linked source selected by the user, preserving shared instances and appearance.
- On reopen, offer a per-open, explicit choice to refresh supported recorded local links; never read a recorded path without that choice. Keep stored previews if refresh is declined or cannot succeed.
- Report missing, unreadable, changed or Unknown supported sources after consent; permit explicit updates of Changed and Unknown sources and preserve the existing Relink to File workflow.
- Preserve read-only handling for unsupported or unsafe records. Require the existing Photoshop specimen matrix before shipment; synthetic fixtures do not substitute for it.

## Capabilities

### New Capabilities

- `interop/linked-smart-object-refresh`: consent-based source refresh and embedded-to-linked conversion.

### Modified Capabilities

- `interop/smart-object-link-repair`: distinguish codec decoding from an explicitly authorized application refresh.
- `ui/layers-panel`: enable Convert to Linked for eligible objects.
- `codec/psd-smart-objects`: author supported external records while preserving unrecognized data.

## Impact

PSD/PSB Smart Object records, application document opening and Smart Object actions, Layers panel, and Rust/Qt regression coverage. This post-CS6 extension does not claim Photoshop interoperability without the specimen matrix required by `document/document-version-policy`.
