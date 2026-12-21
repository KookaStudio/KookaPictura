## Why

`File > Automate > Batch` currently resolves only `Folder` and `Opened Files`
sources (`docs/09-automation/batch-processing.md`, AUTO-003). The native Files
panel replacement for Bridge (#624) has landed and exposes the current folder
and selected files, so the `Bridge` source can now be wired end to end (#1406).
The `Import` source remains deferred until an acquire plug-in provider can hand
documents to Batch.

## What Changes

- Add a `Bridge` variant to the `BatchSource`/`BatchOptions::Source` model,
  serialized as `bridge`, and accept it in validation without a source folder.
- Add `Bridge` to the Batch dialog's Source combo box, with the Folder-only
  controls (`Choose…`, `Include All Subfolders`) disabled for it.
- Resolve a `Bridge` source in `BatchRunner` from the Files panel: the selected
  files when any are selected, otherwise the openable files directly in the
  current Files panel folder. Refuse to start with a diagnostic when the Files
  panel is unavailable.
- Update `PARITY.md` and `ROADMAP.md` to record the Bridge source as shipped
  while the Import source remains tracked by #1406.

## Capabilities

### Modified Capabilities

- `document/batch-processing`: adds the Bridge source resolution and validation
  rule.
- `ui/batch-dialog`: adds the Bridge choice to the Source combo and its
  enablement.

## Impact

- `crates/pictura-script/src/batch/options.rs`: `BatchSource::Bridge` and tests.
- `crates/pictura-app/cpp`: `BatchOptions::Source`, the Batch dialog, the frame
  Files-panel accessor, and `BatchRunner` Bridge input resolution.
- Tests: `tst_batch_dialog` and `tst_batch_run`.
- Trackers: `PARITY.md` and `ROADMAP.md`.
