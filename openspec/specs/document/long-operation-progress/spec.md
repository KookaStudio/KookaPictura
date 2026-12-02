# document/long-operation-progress Specification

## Purpose
Keeps the window responsive while a long operation runs: the work moves to a
worker thread behind a delayed progress window with Cancel, the engine reports
progress and honours cancellation at row boundaries, and a cancel leaves the
document and history exactly as they were.

## Requirements

### Requirement: A long operation runs as a cancellable job

An operation that mutates the document and that the application runs as a
cancellable job SHALL do its work on a worker thread while the GUI thread keeps
processing paints and timers. The wait cursor SHALL appear as soon as the job
starts. A progress window with a Cancel button SHALL appear only when the job
outlasts 250 ms. The window SHALL show the job's progress value (0 to 1000) and
SHALL NOT let user input reach the document until the job has landed. Cancel
and Esc SHALL both request cancellation. The wait cursor SHALL be restored when
the job lands. A non-mutating export batch SHALL be exempt from the worker-thread
requirement: it MAY run through the same modal progress window while pumping
the event loop, because it has no document state to roll back, provided the
wait cursor, delayed window, progress value, and Cancel/Esc behaviour still
apply.

#### Scenario: A quick job shows only the wait cursor [lop_quick_job]

- **WHEN** a cancellable job finishes in under 250 ms
- **THEN** the wait cursor was set while it ran, no progress window was shown, and the cursor is restored afterwards

#### Scenario: A slow job shows the progress window [lop_window_delay]

- **WHEN** a cancellable job is held in flight by its test seam for longer than 250 ms
- **THEN** the `jobProgress` window becomes visible with a Cancel button, and a repeating timer keeps firing while the job runs

#### Scenario: Esc cancels a job [lop_esc_cancels]

- **WHEN** Esc is pressed on a visible `jobProgress` window
- **THEN** the job's cancel callback runs, as it does for the Cancel button

#### Scenario: A non-mutating export reports progress without a worker [lop_export_pumped]

- **WHEN** a Zoomify or Export Layers batch runs through the modal progress window
- **THEN** the window reports progress and Cancel stops the batch between tiles or files, and the document is unchanged

### Requirement: Engine work reports progress and honours cancellation

An engine operation that runs under a job token SHALL check the token's cancel
flag at row or tile boundaries and SHALL stop when the flag is set. A cancelled
operation SHALL report that it was cancelled and SHALL leave its document
unchanged. The token's progress value SHALL never decrease while the operation
runs, and SHALL reach 1000 when the operation completes.

#### Scenario: Progress rises to completion [lop_progress_monotonic]

- **WHEN** a layer transform runs under a job token and a sampler records the progress value after every row
- **THEN** the recorded values never decrease and the last one is 1000

#### Scenario: A cancelled engine operation changes nothing [lop_engine_cancel]

- **WHEN** a layer transform runs under a job token whose cancel flag is already set
- **THEN** the transform reports that it was cancelled, and the document's layer pixels and rect are identical to the input

### Requirement: Cancel leaves the document and history unchanged

When a cancellable job that changes the document is cancelled, the document
SHALL be pixel-identical to its state before the job started, and the history
SHALL have the same states and current index. A job that completes SHALL record
the same history states that the synchronous operation records.

#### Scenario: A cancelled job adds no history state [lop_cancel_unchanged]

- **WHEN** a document-changing job is cancelled while in flight
- **THEN** the composite is pixel-identical to the one before the job, and the history count and index are unchanged

#### Scenario: A large document stays responsive [lop_large_document]

- **WHEN** a long operation runs on a 17000 × 17000 document
- **THEN** the canvas keeps repainting, the progress bar advances, and Cancel returns control within a second

### Requirement: Whole-document commands run as cancellable jobs

An interactive Image Size, Canvas Size, Rotate (the quarter turns and
Arbitrary), Flip, mode conversion, bit-depth or HDR conversion, Merge Down,
Merge Layers, Merge Visible, Merge Clipping Mask, or Flatten Image on a
document of 4 MP or more SHALL run its engine on a worker as a cancellable job,
while the document and history stay unchanged until the job lands. A completed
job SHALL record the same single history state as the synchronous command. A
cancelled job SHALL leave the document pixel-identical and the history count
and index unchanged. A command on a smaller document, or one not issued from
the menus or panels, SHALL apply at once.

#### Scenario: A large rotation runs as a job [lop_whole_image_job]

- **WHEN** Image > Image Rotation > 90° CW runs on a 2400 × 1800 document whose job is held by the test seam
- **THEN** the progress window appears, and on landing the document is 1800 × 2400 with one added `"Rotate"` history state

#### Scenario: A large arbitrary rotation runs as a job [lop_arbitrary_rotate_job]

- **WHEN** Image > Image Rotation > Arbitrary runs at 15° on a 2400 × 1800 document whose job is held by the test seam
- **THEN** the progress window appears, the document is unchanged while the job is held, and on landing the canvas has grown to the rotated bounds with one added `"Rotate"` history state

#### Scenario: A cancelled whole-document command changes nothing [lop_whole_image_cancel]

- **WHEN** Flatten Image runs on a large two-layer document and Cancel is pressed while its job is held
- **THEN** the layer count, the history count and index, and the displayed pixels are unchanged, and the command applied afterwards adds one state

#### Scenario: A merge job reports the merged layer [lop_merge_job]

- **WHEN** a Merge Down job lands
- **THEN** the merged layer is the active target and the reported outcome names its path and the two layers it replaced

#### Scenario: A small document applies at once [lop_small_sync]

- **WHEN** a rotation runs on a 64 × 48 document
- **THEN** no progress window appears, the job delay seam is never reached, and the rotation has applied when the command returns

### Requirement: A job reports the progress its engine can count

A whole-document job SHALL report real progress when its engine can count its
work: resampled rows for Image Size, layers for Rotate and Flip, and composited
rows for Merge and Flatten. A job whose engine cannot weigh its passes (Canvas
Size and the mode, depth and HDR conversions) SHALL show a busy bar. A counted
engine SHALL check the cancel flag at each row, layer or band, and a cancelled
engine SHALL report that it was cancelled.

#### Scenario: Counted engines report every unit [lop_counted_progress]

- **WHEN** Image Size, Rotate, Flip, Merge Down and Flatten each run under a job token on a three-layer document
- **THEN** each reaches the last value before completion (999), so every declared unit was reported

#### Scenario: A job that cannot count shows a busy bar [lop_busy_bar]

- **WHEN** a cancellable job reports a negative progress value, as an 8-to-16-bit conversion on a large document does
- **THEN** the visible progress window shows a busy bar and never a percentage

#### Scenario: A cancelled engine stops early [lop_engine_stops]

- **WHEN** Image Size, Rotate and Flatten run under a job token whose cancel flag is already set
- **THEN** each reports that it was cancelled, without resampling a row, rotating a layer, or compositing a band

### Requirement: Whole-document commands publish edits only on success

An operation using the shared whole-document command path SHALL deliver its operation status whether executed immediately or on a worker. An unwinding panic during staged engine work SHALL complete as `OP_ERR_PANIC`. An invalid-argument preflight refusal, including one before the shared helper, SHALL report `OP_ERR_INVALID_ARG` through the Qt command adapter, while admission refusals and legitimate no-ops retain distinct outcomes. A cancellation observed before publication SHALL report `OP_ERR_CANCELLED`. None of these outcomes SHALL publish staged pixels, geometry, or command results, advance the history index, add a history state, change the document's dirty state, or leave the command busy. A worker whose source generation, revision or history identity has changed SHALL complete its own attempt as `OP_ERR_CANCELLED` without failure feedback, discard its staged result and leave newer state and status intact. A successful command SHALL publish once and report `OP_OK` with its command result.

#### Scenario: A whole-document engine panics after changing staged pixels [os_document_panic]

- **WHEN** a rotation panics after modifying staged state, once on the synchronous path and once on a worker
- **THEN** each command completes with `OP_ERR_PANIC`, the visible document and history stay intact, and a later successful rotation reports `OP_OK` with one new history state

#### Scenario: A whole-document command refuses invalid input [os_document_refused]

- **WHEN** a shared whole-document command returns a validation refusal after a prior successful command
- **THEN** Qt receives `OP_ERR_INVALID_ARG` without a previous command's result, and the document, dirty state, and history remain as they were after the prior command

#### Scenario: A whole-document cancellation has a distinct outcome [os_document_cancel]

- **WHEN** a whole-document worker is cancelled before its result is installed
- **THEN** Qt receives `OP_ERR_CANCELLED` without error feedback or a committed result, and the pixels, dirty state and history are unchanged

#### Scenario: A stale ordinary worker does not publish [os_document_stale]

- **WHEN** an ordinary shared whole-document worker is held while a newer edit or replacement changes its source identity
- **THEN** the original attempt completes as cancelled without failure feedback, its staged result is discarded, and the newer document, history and status remain intact

### Requirement: Bounded tile batches share job progress and cancellation

The render scheduler SHALL run caller-bounded tile batches on the CPU
executor using the operation's progress and cancellation token. It SHALL
account for a batch's work once that batch completes and SHALL leave final
completion to the operation. When cancellation is observed, it SHALL stop
admitting work, join work already in flight, and return cancellation. A batch
aborted by cancellation SHALL contribute no progress. The scheduler SHALL
make its final cancellation check after joining the batch; cancellation
requested after this check MAY leave the completed batch accounted for.

#### Scenario: Completed batches report their weight [tjs_progress]
- **WHEN** a caller runs successive tile batches within an existing job stage
- **THEN** each batch accounts for its completed work exactly once and only the operation may report final completion

#### Scenario: Cancellation aborts a tile batch [tjs_cancel]
- **WHEN** a tile batch starts with a cancelled token or is cancelled while running
- **THEN** the scheduler reports cancellation, joins dispatched tasks and accounts for no work from the aborted batch while retaining any completed batch's progress

### Requirement: Tiled Free Transform stops at block boundaries

The tiled Free Transform resampler SHALL check cancellation before each
destination block, discard the incomplete plane, and refuse a cancelled
layer transform before editing document pixels or geometry. Successful
output SHALL retain the existing sample values and strip-based memory
behaviour.

#### Scenario: A transform cancelled mid-strip discards its work [tjs_transform_cancel]
- **WHEN** cancellation is requested during a block of a multi-block layer transform
- **THEN** the resampler stops before another block starts on that task and the transform returns without publishing pixels or geometry

#### Scenario: A completed transform keeps the existing output [tjs_transform_output]
- **WHEN** a tiled transform completes under a job
- **THEN** progress advances during the transform and the pixels match the dense resampler

#### Scenario: An aborted selection resample yields no mask [tjs_selection_cancel]
- **WHEN** a Free Transform selection mask resample cannot start because its job is cancelled
- **THEN** it yields no replacement mask, preserves the source mask and leaves memory errors distinct
