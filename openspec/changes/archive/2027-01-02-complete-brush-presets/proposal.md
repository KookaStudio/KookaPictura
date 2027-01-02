## Why

Issue #608 tracks the remaining BRU-006 gaps. Users need a persistent place to browse and manage brushes and a way to exchange the list with other applications.

## What Changes

- Add a Brush Presets dock backed by the picker library.
- Read legacy ABR records, apply media and dynamics descriptors, and offer best-effort ABR v10.1 export alongside native storage.

## Capabilities

### New Capabilities

- `tools/brush-preset-libraries` covers panel interactions and brush library interchange.

### Modified Capabilities

None.

## Impact

Touches pictura-codec, the app preset bridge, Qt panels and coverage trackers. No new dependencies or external assets.
