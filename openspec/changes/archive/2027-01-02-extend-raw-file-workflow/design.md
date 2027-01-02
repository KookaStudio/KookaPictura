# Design

## Context

The coordinator owns a loading PictureView and the raw dialog edits a shared settings map. The pending decode currently contains both the full source and a preview. The DNG worker already checks file identity before writing.

## Goals / Non-Goals

Keep settings per source and workflow choices per user. Reuse existing color profiles, merge operations and compatible XMP fields. No claim of proprietary Adobe processing equivalence.

## Decisions

- Retain lightweight filmstrip entries with path, identity, thumbnail, opening settings, edited settings and snapshot state. Decode on activation and process output sequentially under the existing memory budget. Invalidate pending preview work on source changes.
- Resolve file edits before camera overrides. Isolate persisted snapshots by source and stage edits until a saving action. Open Copy bypasses both embedded and external record writes.
- Keep output options separate from adjustment presets. Validate dimensions before allocation, resize and sharpen after development, use the color engine to convert native samples and attach the target profile. Write print resolution independently. Use the existing DNG worker for raw preservation.
- Use one group mapping for preset creation and synchronization. Validate version and bounds on import, preserving unsupported metadata on record updates.
- Route explicit rendered sources through the raster decoder. Only opt-in handling of saved edits changes normal JPEG or TIFF routing.

## Risks / Trade-offs

Re-decoding can add latency. Check source identity before reusing edits, surface read failures, and keep the previous item usable on failed activation. Validate destinations against the entire source selection before writing. Limit each format to supported depths and warn about unsupported conversions.

## Migration Plan

Default to the existing native 16-bit sRGB development and ordinary raster opens. Continue reading existing whole-settings presets. New preferences have defaults and require no conversion of existing documents.
