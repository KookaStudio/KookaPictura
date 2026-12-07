# Design

## Drop route

`FileDropRouter` no longer places anything itself. On a canvas drop it accepts
the event and queues `placeDocuments(frame, paths)` with a zero-delay timer on
the frame. The sequence waits in nested event loops for each Free Transform
and shows modal prompts; running it inside the drop handler would hold the
platform drag (the source application stays in its drag loop). The existing
re-entry guard in `placeDocuments` refuses a second batch dropped while one
runs, and `placeDocuments` refuses while a transform session is active.

## Place job

`start_place_job(view, path, native)` takes the view's open-policy override on
the GUI thread (set by the profile prompt) and starts a document job through
the same machinery as `start_source_job` (#1278): the worker gets a
plane-shared snapshot of the document, places the file into it, and the
landing installs the snapshot as one "Place" state, selects the new layer, and
damages its influence rect. The job always runs as a job, whatever the
document size, because its cost is the file, not the document. A document that
changed while the worker ran is not replaced: the job reports `Cancelled`, as
other source jobs do.

The worker's work, shared with the synchronous bridge calls:

- native (`.psd`/`.psb`): read, `place_smart_object`, fit;
- raster: `read_capped`, `decode_import` (its Qt edge is already serialized
  by a mutex for the open workers), `convert_placed_rgba`, then
  `raster_smart_object_payload` and `place_embedded_raster`, fit.

The job's bar is busy (decode cannot count its rows). `placeDocuments` drives
it through `runCancellableJob`: a cancel or a `Cancelled` finish means the user
skipped the file, so the continue prompt follows when more files remain. A
refusal (undecodable, over budget) goes to the failure summary as before.

## No proxy

The old pipeline appended a raster layer, converted it (copying its channels
into a new document and `write_psd`-ing that), then cleared the channels.
`convert_to_smart_object`'s payload authoring becomes
`embedded_source_payload(mode, depth, source, copy)`, and the place path calls
it with a raster layer it builds but never inserts. The inserted layer is a
channel-less `layer_from_parts` with the payload, filename `<stem>.psd`. A
`pictura-render` test writes both documents and compares the bytes.
