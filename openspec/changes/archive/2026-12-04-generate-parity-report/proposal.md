## Why

Feature PRs that edit separate capability rows still conflict on the shared coverage paragraph, headline, category counts, and newest assessment.

## What Changes

- Generate current coverage from the capability inventory in local and CI reports.
- Keep routine parity and roadmap edits together. Keep the existing assessment history and add snapshots on releases or explicit assessments.

## Capabilities

### Modified Capabilities

- `meta/parity-tracker`

## Impact

`PARITY.md`, the parity checker, CI job summaries, and contributor instructions.
