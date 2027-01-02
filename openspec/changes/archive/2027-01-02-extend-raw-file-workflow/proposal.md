# Proposal

## Why

The #473 audit found that interactive Raw opens only develop a single source to 16-bit sRGB. Users need to select output settings, review a shoot and reuse edits safely across files.

## What Changes

- Add Open Image, Open Copy and a persistent Open Object preference.
- Choose output profile, precision, size, resolution and sharpening for rendered output.
- Extend Save Image with numbered batches, JPEG, TIFF and PSD while retaining DNG options.
- Add source-aware settings commands, camera defaults, selective presets, persistent snapshots and a filmstrip with synchronization and merge commands.
- Allow explicit JPEG and TIFF development and opt-in handling of existing edits.

- Hide snapshots in Filter and allow user profiles and local detail enhancement for Raw output.

## Capabilities

### New Capabilities

- `document/raw-file-workflow` covers the interactive development session, library and output.

### Modified Capabilities

None. Existing raw decode, DNG storage and noninteractive defaults remain in effect.

## Impact

The Qt raw dialog, import coordinator, preferences, Save Options and the Rust open and export jobs share these changes. Use existing codecs, profile transforms and merge operations. New data is scoped to the user's settings and source records.
