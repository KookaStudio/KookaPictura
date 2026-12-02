# Proposal

## Why

The Automate menu still marks Conditional Mode Change and Crop And Straighten Photos as unimplemented. Actions cannot record the documented mode guard, and users cannot split a scanned sheet into straightened photos.

## What Changes

- Record a source-mode set and target mode in one Conditional Mode Change action step; evaluate against the active document at playback and use existing mode conversion behavior.
- Detect and straighten separate photos from a scan into separate documents, including the documented Alt/Option selection gesture.
- Keep the other #619 Automate commands pending. The detector handles a bounded class of well-separated scans and is partial #619 coverage, not a claim that every scan works; private action persistence is not an Adobe interchange claim.

## Capabilities

### New Capabilities

- `document/conditional-mode-change`: recording and playback of the guarded mode conversion.
- `imaging/crop-and-straighten-photos`: scan detection and separate straightened documents.

### Modified Capabilities

None.

## Impact

Actions recording, playback and serialization; existing Image Mode conversion and menu wiring; image processing and document creation; Qt and Rust tests. No new dependency is proposed. The shared command catalogue is also used by other menu work; coordinate changes with #597.
