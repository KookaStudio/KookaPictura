# Design

## Context

The histogram bridge reads the live document from `PictureView` on a worker.
Two preview paths change that document without committing history:

- An adjustment dialog's worker replaces the previewed pixel layer in
  `session.doc` and keeps the pre-preview layer in `FilterPreview.baseline`;
  `AdjustJobs.preview` is set while the dialog's preview is active.
- The Properties panel edits an adjustment layer through `edit_adjustment`,
  which keeps the pre-gesture layer in `DisplayPreview.pre_layers` with
  `PreviewKind::Adjustment`.

The live display pyramid may already contain preview patches, while the
Properties panel's display preview does not patch the stored composite. Both
histograms therefore need to come from the documents, not from the display
snapshot.

## Decisions

### Preview detection and original document

`histogram_start` asks the view for the pre-preview document:

- With an active Properties display preview of kind `Adjustment`, clone the live
  document and put every `pre_layers` entry back at its path.
- Otherwise, when `AdjustJobs.preview_active()` and the live session holds a
  layer `FilterPreview`, clone the live document and restore the previewed
  layer from `preview.baseline.original(layer)`.

The adjusted bins are computed from the live document; the original bins from
the restored clone, with the same Source and cache/uncached request. When a
preview is active, `snapshot` is not used for either read: both composite at the
requested cache level so neither can see patched display tiles or a stale stored
composite. For source-mode (CMYK/Lab) documents the adjusted read skips retained
source plates and encodes its working composite, because the Properties panel's
display preview leaves the stored composite at the pre-gesture pixels; the
original read may still use retained plates.

### Encoding

The histogram result header gains a fifth element, `has_original`:
`[levels, extras, pixels, cache_level, has_original]`. It is followed by the
adjusted planes, and when `has_original` is 1, by the original planes in the
same order and size. A single read keeps the same header with `has_original = 0`.

### Drawing the pair

`HistogramPanel` keeps `originalPlanes_` beside `planes_` and `previewActive_`.
For the topmost histogram:

- Colors draws the adjusted red/green/blue series plus original background
  series in dimmed channel hues.
- RGB/Composite and a single channel draw the adjusted series plus one original
  background series in neutral translucent gray.

All Channels plots draw the adjusted channel series plus its original
background series. `HistogramView::Series` gains a `background` flag; the view
draws background series first with source-over blending, then the adjusted
series with the existing additive mode. The peak is shared across all series so
the pair is comparable. The statistics block continues to describe the adjusted
bins.

### Staleness on cancel

`image_adjust_preview_cancel` bumps `content_revision` when it restores a live
preview, so an in-flight histogram read captured during the preview cannot land
as current after cancel. The cancel path's existing region damage still
schedules the panel's next refresh.

## Risks

- **Preview read cost.** A preview refresh composites both documents at the
  cached level (or streams both uncached). Preview edits are user-paced and
  already composite on the canvas; the histogram worker keeps it off the GUI
  thread.
- **Display styling.** PAN-015 names the original and adjusted histograms but
  does not specify colors; the neutral/dimmed background series is an
  approximation that keeps the existing channel colors readable.
