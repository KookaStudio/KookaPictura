# Design

## Engine dispatch

`impl_pictura_raw.rs` gets one private function, `apply_raw(doc, path,
settings) -> bool`, which holds the target dispatch now inline in
`apply_pictura_raw_filter`: `apply_pictura_raw` when
`can_replace_smart_object_contents` accepts the path, else
`apply_pictura_raw_destructive`. The synchronous bridge call and the job both
call it, so they produce the same document.

## Job

`start_pictura_raw_job(view, path, settings_text)` is a free function declared
in the document-job bridge next to `start_place_job`. It refuses (returns false,
starts nothing) on a read-only view, while a modal transform blocks edits, or
when the target is ineligible (the `layer_can_apply_pictura_raw` predicate), and
otherwise calls `PictureView::start_job("Pictura Raw", op, land)` (#1278). That
always runs as a busy-bar job, because the cost is the layer's source, not the
canvas size.

- `op` runs on the worker against the plane-shared snapshot. It records the
  layer's influence rect, calls `apply_raw`, and returns `None` on a refusal (no
  state, `document_job_finish` reports not applied). On success it returns an
  `Outcome` whose `rect` is the influence before.
- `land` returns `structural(before, after)` with the influence after, measured
  on the landed document. A bounded structural edit recomposites the damaged
  region; when it covers the whole canvas the edit layer falls back to a full
  rebuild, as the synchronous path always does.

The synchronous call keeps `Edit::Structural { damage: None }`. The job's
bounded damage is checked against it by a pixel-parity test, so a wrong damage
rect fails the test.

## Cancel

The camera-raw engine has no cancel checkpoints. Cancel marks the job
cancelled: `take_document_job` drops the result, nothing lands, and the worker
finishes on its own thread. This is the existing behaviour for every source job
whose engine cannot stop early. A `ponytail:` comment marks it.

## Shell

`applyPicturaRaw(parent, view, path, settings)` in `pictura_raw_dialog.cpp`
wraps `runSourceCommand(parent, view, tr("Pictura Raw"), start)`. The menu
handler calls it after the dialog's OK in place of the direct bridge call. Tests
call it directly, because the dialog is modal.

## Limits

The landing's recomposite still runs on the GUI thread, as it does for every
#1278 command. With a bounded damage rect it covers only the layer's reach.
