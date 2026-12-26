## Why

#522 closes the gap between the Notes panel contract and the document model. Notes lose authors and icon colours, and cannot reliably be reopened.

## What Changes

Add Note tool controls, per-note metadata and text annotation persistence in PSD, TIFF and PDF. Keep icons outside pixel data.

## Capabilities

### New Capabilities

- `ui/notes-annotations` covers Note options and saved text notes.

## Impact

Core markers, the Qt tool and overlays, PSD global tagged blocks, TIFF metadata and PDF annotation import/export. No new dependencies.
