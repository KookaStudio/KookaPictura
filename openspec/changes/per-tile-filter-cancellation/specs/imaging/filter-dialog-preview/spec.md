# Spec Delta

## MODIFIED Requirements

### Requirement: Filter commits run off the UI thread

Applying a filter from the menu, Last Filter or the Filter Gallery SHALL
filter the layer, composite the changed region and capture history on a worker
thread, then swap the results in on the UI thread. Editing input SHALL wait while
it runs, paints and timers SHALL continue, and a window with progress and a
Cancel control SHALL appear when the commit outlasts a quarter second. Cancel
and Escape SHALL signal cancellation of the running work. A zoomed-out
dialog's canvas preview SHALL stay up until a successful commit lands; a
cancelled commit SHALL remove it and restore the pre-preview presentation. The result SHALL
equal the synchronous commit. A refused commit SHALL leave the document and
history unchanged.

#### Scenario: A background commit equals the synchronous one

- **WHEN** a Gaussian Blur is committed on a worker
- **THEN** the layer and the stored composite equal the synchronous commit's, and history gains one state

#### Scenario: A locked layer is refused before the worker starts

- **WHEN** a commit is started on a pixel-locked layer
- **THEN** it is refused with a reason, no worker starts, and the document and history are unchanged

### Requirement: Large whole-layer previews run on the worker at full zoom

At 100% canvas zoom or above, when the preview covers more than 4 MP of
document and the filter's descriptor marks it whole-layer, the filter dialog
SHALL run the preview on the exact-preview worker instead of filtering the live
layer on the GUI thread. The GUI thread SHALL keep the last displayed picture
and keep processing events; the worker SHALL filter the whole layer with the
dialog's values and reduce the result to the preview region and scale. The
preview region and scale SHALL be capped to the same 4 MP budget used by the
reduced copy, and the exact picture SHALL be installed on the canvas when it
lands. A newer parameter change SHALL supersede an older request, with one
worker running at a time. Cancel SHALL drop the request and leave the layer,
composite, and history unchanged. A commit of the same values SHALL reuse the
worker's filtered layer instead of filtering again. A layer-mask target SHALL
run a large whole-layer preview on a worker and restore its pre-preview mask
on cancellation.

#### Scenario: The event loop stays live during a large whole-layer preview [fdp_full_zoom_worker]

- **WHEN** a whole-layer filter preview over more than 4 MP is held in flight by the test seam at 100% zoom
- **THEN** a repeating timer keeps firing with no gap over 50 ms, the canvas keeps repainting, and the canvas shows the exact picture once the worker lands

#### Scenario: Cancel leaves the document unchanged [fdp_full_zoom_cancel]

- **WHEN** a large whole-layer preview is cancelled before or after its worker finishes
- **THEN** the layer, the composite, and the history equal their state before the preview, and the canvas preview is removed

#### Scenario: A commit reuses the worker result [fdp_full_zoom_commit]

- **WHEN** OK is pressed after the exact picture for the same values is ready
- **THEN** the commit installs the layer the worker filtered and records one history state

#### Scenario: A layer-mask target previews on a worker [fdp_full_zoom_mask]

- **WHEN** a whole-layer filter preview over more than 4 MP at 100% zoom targets a layer mask
- **THEN** the dialog previews the mask on a worker, remains responsive, and Cancel restores the mask exactly

