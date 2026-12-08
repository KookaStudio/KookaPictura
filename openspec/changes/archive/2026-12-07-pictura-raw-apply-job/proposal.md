# Proposal

## Why

Filter > Pictura Raw… applies its settings in one synchronous bridge call,
`apply_pictura_raw_filter`, from the dialog's accept path (#1204). On a large
smart object the full-resolution camera-raw render runs on the GUI thread, and
the window stops responding until it ends. Other long commands (Place, Relink,
Edit Contents, Image Size) already run as document jobs with a progress window
(#1278); Pictura Raw bypasses that path.

## What Changes

- A new bridge function `start_pictura_raw_job(view, path, settings)` runs the
  Pictura Raw apply as a busy-bar document job, whatever the document size:
  the worker filters a plane-shared snapshot. Both targets go through it: the
  retained camera-raw smart filter on an embedded smart object, and the
  destructive filter on a plain raster layer.
- The landing installs the snapshot as one "Pictura Raw" history state and
  damages the layer's influence rect before and after. Cancel, a refusal, or a
  document changed while the worker ran leave the document and history
  unchanged.
- The Filter > Pictura Raw… menu command drives the job through
  `runSourceCommand`, so the progress window with Cancel shows after 250 ms.
- The synchronous `apply_pictura_raw_filter` stays for the API and scripts and
  shares the engine dispatch with the job.

## Capabilities

### New Capabilities

- `document/pictura-raw-job`: Filter > Pictura Raw… applies as a cancellable
  document job with one history state.

### Modified Capabilities

None.

## Impact

`impl_pictura_raw.rs`, the document-job bridge in `save_jobs.rs` (one new
function; the bridge file count is unchanged), the verb manifest,
`pictura_raw_dialog.{h,cpp}` (a new `applyPicturaRaw` shell function) and the
menu handler in `menu_registrar.cpp`. Tests are added to `tst_pictura_raw`. No
new dependencies.
