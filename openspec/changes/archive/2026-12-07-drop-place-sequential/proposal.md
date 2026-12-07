# Proposal

## Why

Dropping several image files on the canvas places all of them at once and then
starts Free Transform on the last one only; the others sit unpositioned beneath
it (#1722). File > Place already places one file, transforms it, and only then
places the next. Placing is also heavy: `place_image` reads, decodes, colour
converts, builds a full-size raster proxy, serializes the embedded source, and
then throws the proxy away, all on the GUI thread inside one edit. A
multi-file drop runs that N times with no event-loop turn and reads as a hang.

## What Changes

- A canvas drop hands its files to the File > Place sequence after the drop
  event returns: one placement, its own Free Transform, then the next. The
  profile prompt, the vector page chooser, Escape/Cancel rollback with the
  continue prompt, and the failure summary all apply to drops.
- Each Place (from the menu or a drop) reads, decodes, colour converts and
  serializes the embedded source on a worker as a document job. A placement
  taking longer than 250 ms shows the progress window with Cancel. Cancel skips
  that file and asks whether to continue.
- A placed raster is embedded straight from its decoded pixels. The raster
  proxy stage is removed; the placed layer is byte-identical to the old
  pipeline's.
- The synchronous `place_image` / `place_smart_object` bridge calls (API,
  actions) keep their behaviour and share the new engine path.

## Capabilities

### New Capabilities

- `document/place-job`: Place runs its file work as a cancellable job and
  embeds a raster without a proxy.

### Modified Capabilities

- `interop/file-drop-routing`: A canvas drop places its files one at a time,
  each with its own Free Transform, through the File > Place sequence.

## Impact

`file_drop_router.cpp`, `frame_place.cpp`, a new `start_place_job` bridge
function next to the document-job bridge, a new
`pictura-render` `smart_object_place` module, and the `lpr_file_drop` /
`lpr_free_transform` self-test checks, whose canvas-drop parts move to the new
Qt suite `tst_drop_place`. No new dependencies.
