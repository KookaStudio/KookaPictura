# DNG settings and previews

## Why

Raw open can read settings embedded in DNGs, but OK and Done write to external stores. Issue #1484 adds in-file settings and the settings-menu commands for portable records and updated thumbnails.

## What Changes

- Save OK and Done settings inside an existing DNG. Keep the existing external store order by default. Add the File Handling preference to ignore DNG sidecars and prefer embedded settings.
- Export the Camera Raw database record to the raw file's sidecar or embed it in a DNG.
- Refresh the DNG thumbnail and JPEG preview using the dialog's current settings.
- Preserve the original raw payloads and unrelated TIFF tags during a DNG update.

## Capabilities

### New Capabilities

- `codec/dng-metadata-update` covers lossless container updates for settings and previews.

### Modified Capabilities

- `document/raw-settings-storage` covers DNG settings saves and the settings menu.
- `document/raw-open` covers seed precedence with the Ignore Sidecar preference.

## Impact

The existing native TIFF reader, the DNG writer and preview encoder, the Camera Raw stores and open dialog, typed preferences, and the raw-open tests. No new dependencies.
