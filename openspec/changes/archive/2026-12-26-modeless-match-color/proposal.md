## Why

Match Color currently blocks the Info panel and omits the current document from Source. Info also inherits a darker scroll background (#575).

## What Changes

Show a modeless Match Color dialog, keep Info interactive and use its panel surface. Allow matching layers of the current document. Keep preview separate from edits and end stale sessions safely.

## Capabilities

### Modified Capabilities

- `imaging/image-adjustments` adds modeless Match Color and same-document sources.
- `ui/info-histogram-panel` specifies the Info background.

## Impact

Qt command, dialog, canvas sampler, Info and theme, Rust preview bridge and Qt regression tests.
