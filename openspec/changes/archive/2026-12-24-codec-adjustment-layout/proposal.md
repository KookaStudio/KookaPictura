# Proposal

## Why

Properties and PSD decoders independently describe adjustment fields (#1851). An edit can target the wrong channel or descriptor item and still decode successfully.

## What Changes

- Expose typed parameter metadata, reads and edits in the codec for each editable block, sharing field definitions with decoding.
- Build Properties controls and route edits through that API while retaining existing editor signatures, reset behavior and special encoders.
- Check every editable kind against independent expected controls and decoded edits, including preservation of unrelated data.

## Capabilities

### New Capabilities

- `codec/adjustment-parameters` provides mode-aware schemas and typed access to PSD adjustment fields.

### Modified Capabilities

None. The Properties and PSD round-trip contracts remain unchanged.

## Impact

Changes affect pictura-codec layer content and pictura-render adjustment_params plus their Rust tests. No new dependency, Qt change, file format change or decoder dispatch redesign is needed.
