## Why

Open As now lists files of any extension (#2074), so more documents have a path whose extension does not match their content. Review of that change found three faults: File > Revert flattens a misnamed Photoshop file (#2078), File > Save fails on a misnamed image without offering Save As (#2079), and the TIFF type accepts camera raw files.

## What Changes

- Revert and the automatic reload choose the decoder from the file's content.
- File > Save opens Save As when the path's extension has no save format.
- Open As refuses a camera raw file chosen as another format.

## Capabilities

### New Capabilities

### Modified Capabilities

- `document/document-lifecycle` adds the Revert and Save requirements.
- `interop/open-as` adds the camera raw refusal.

## Impact

`decode_for_revert()` and the raster decoder in `open_jobs/imp.rs`, and `savePathNeedsFormatDialog()` in `dialogs.cpp`, which the control server also uses to refuse a save that needs a dialog.
