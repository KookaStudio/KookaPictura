# Optional diagnostics for Pictura

Discussion draft for [#644](https://github.com/KookaStudio/KookaPictura/issues/644).
The release scope is undecided. This note proposes how to apply the
[logging and telemetry policy](../11-cross-cutting/logging-and-telemetry.md#telemetry-policy-opt-in-privacy-preserving).
It authorizes no collection or endpoint. Application logs, document history
and crash records have separate lifecycles.

## Open decisions

- [ ] Choose deferral, local-only diagnostics, or local diagnostics with optional
  remote submission. Deferral leaves telemetry inactive. Local-only diagnostics
  keep an inspectable queue on the device.
- [ ] If proceeding, approve the event and field allowlist, maximum queue size
  in bytes, maximum event age, and the consent, inspection and withdrawal UI.
  Decide whether an install identifier is needed.
- [ ] For remote submission, approve the operator, purpose, HTTPS destination,
  server retention policy, network permissions and user disclosures. Agree on
  what users see before opting in, including the schema and retention limits.

## Proposed acceptance criteria

The following SHALL statements are conditional proposals for a future runtime
change. Only the criteria for the chosen scope would enter OpenSpec.

### Any collection

Telemetry SHALL default to off. Collection SHALL require explicit local
consent. A disabling policy or `KOOKA_PICTURA_NO_TELEMETRY=1` SHALL block
both collection and transmission even with saved consent. Withdrawing local
consent SHALL immediately stop both, revoke upload consent and delete all
pending events and any telemetry install identifier. Withdrawal cannot recall
data already sent.

Events SHALL use only documented names and allowlisted fields. The schema
SHALL exclude image and document content, metadata such as XMP and EXIF,
paths, filenames, layer names, clipboard content, window titles and free-form
user text. Users SHALL be able to inspect the exact queued JSON, export it
and clear the queue.

The queue SHALL have a documented finite byte limit and maximum event age
covering all events, including local-only and offline data. The queue SHALL
reject a single event larger than the cap and otherwise evict the oldest
events first until the new event fits. Events SHALL expire at the age limit.
The app SHALL purge expired events while running and on startup before
display, export or upload. Retries SHALL preserve the original collection time.

If used, an install identifier SHALL be random, independent of account,
license and hardware, and resettable by the user. Reset SHALL discard pending
events carrying the old identifier. Telemetry consent SHALL never authorize
crash-report upload. Each report SHALL require its own explicit send action.

### Optional remote submission

The app SHALL make no telemetry request without a project-approved destination
and separate explicit consent for the disclosed purpose and destination.
Upload SHALL require that same consent at collection and at transmission.
A change to either purpose or destination SHALL require fresh opt-in.
Events collected locally or under earlier consent SHALL never become eligible
under a later grant.

Withdrawing only upload consent SHALL immediately stop transmission and
retries, delete pending upload events and any remote install identifier,
and preserve local-only events and local collection. Subsequent collection
SHALL remain local until fresh remote consent.

The sender SHALL use HTTPS only, reject invalid certificates and refuse
redirects to plaintext or unapproved destinations. It SHALL respect network
restrictions without requesting broader permissions for diagnostics.

## Proposed checks

These are review prompts. A runtime change would need its own test plan
with named automated tests before implementation.

| Scenario | Steps | Expected | Coverage |
| --- | --- | --- | --- |
| `telemetry_disabled` | Record and flush on a fresh install. Repeat with saved consent, pending data and the environment override, then with disabling policy. | No new event or request in any run. | manual: no telemetry recorder or sender exists to observe |
| `telemetry_withdrawn` | Enable both scopes, queue data, withdraw local consent, record, flush and restart. | Both scopes off, queue and ID gone, no recording or requests. | manual: no consent store or queue to exercise |
| `telemetry_remote_withdrawn` | Keep one local event, queue one upload, revoke only upload, record again, then re-enable upload and flush. | Upload and retries stop. Upload event and remote ID vanish. Both local events stay local. | manual: no separate upload control or sender |
| `telemetry_inspection` | Try unknown events and forbidden fields. Compare approved queued JSON with the viewer and export, then clear. | Only allowlisted data appears, both copies match and the queue empties. | manual: schema and viewer await approval |
| `telemetry_size` | Fill the queue with dated events, add one that requires eviction, then try one larger than the cap. | Oldest events go first, total bytes stay within the cap and the oversized event is rejected. | manual: byte cap and queue are undecided |
| `telemetry_age` | Advance offline local and upload events to just before and then exactly to expiry. Repeat across restart and retry. | Events survive until the limit, then disappear before inspection, export or send. | manual: age limit and queue are undecided |
| `telemetry_identifier` | If IDs are used, review the random source and inputs, reset with queued data and withdraw local consent. | No account, license or hardware input. Reset replaces the ID and removes linked events. Withdrawal deletes the ID. | manual: ID use and generator are undecided |
| `telemetry_crash` | Grant both consents and trigger a crash report. Flush telemetry without choosing to send the report. | No report leaves without a separate send action. | manual: no combined consent flow exists |
| `telemetry_no_destination` | Attempt to flush without an approved destination and again without network permission. | No telemetry request or permission escalation. | manual: no remote sender exists |
| `telemetry_https` | Try HTTP, invalid TLS, downgrade and off-destination redirects with a controlled server. | No payload reaches an insecure or unapproved target. | manual: no sender to connect to a test server |
| `telemetry_local_to_remote` | Queue locally, approve a destination, flush, opt in remotely, record again and flush. | No request before opt-in. Only the new event can upload. | manual: no upload consent flow exists |
| `telemetry_remote_scope_changes` | Queue under remote consent. Change purpose or destination independently. Flush before and after fresh opt-in. | No request before fresh consent and no earlier event sent under the new grant. | manual: no consent scope tracking exists |

## If approved

- [ ] Prepare a runtime OpenSpec change for the selected scope and map each
  applicable check to automated coverage, using a recording transport for
  network assertions.
- [ ] Implement and verify the approved behavior across startup, Preferences
  and local state, adding a sender only if approved.
- [ ] Review and update the coverage trackers and archive the completed
  change in the PR that ships the feature.
