# Design

## Context

Filter jobs stage a cloned document and already reject stale publication. Dropping their handles currently detaches the work. Exact previews have a single worker, coalesce requests and can transfer a matching worker to a commit. Kernels include local, multi-pass, global and ported algorithms; a generic crop-and-filter loop would change global coordinates, neighbourhoods, randomness and results. Some GPU dispatches cannot be preempted after submission.

## Goals / Non-Goals

**Goals:** Stop the actual work, preserve atomic publication and existing output, and measure cancellation-to-worker-exit rather than time to dismiss a dialog.

**Non-Goals:** Changing filter algorithms, introducing a tile scheduler, or claiming the timing target without measurement.

## Decisions

Reuse the existing shared `JobProgress` cancellation token and propagate it through filter stages and parallel tasks. Poll at bounded spatial or equivalent algorithmic work boundaries, including setup and multi-pass loops; cancelled staged buffers are never published. A wrapper that checks only before and after the entire filter is insufficient. Preserve global coordinates and source access for algorithms whose results depend on the whole image. Capture tokens before Rayon fan-out because the existing job context is thread-local. Ported seeded filters serialize on `SEED_LOCK`; waiting for this lock must also observe cancellation, and releasing it must restore the seed even after cancellation.

Each preview and commit owns a token. Superseding a preview cancels its old token; committing an identical running preview transfers ownership rather than cancelling it. For Quick Mask, match the original coverage even when filtered coverage is already displayed, and verify that the displayed state still belongs to the preview at handoff. Explicit cancellation signals any transferred token as well as the commit. Recheck cancellation before publication, and do not retry a cancelled preview as a fresh filter.

GPU work must be split into bounded dispatches or routed to a cancellable CPU path for cancellable jobs; do not assume an in-flight dispatch can be interrupted. Include extraction, postprocessing, and sequential stages in the audit so a kernel-only check cannot hide a long uncancellable interval.

## Risks / Trade-offs

- [Global algorithms or large aprons do not decompose as independent crops] → retain global inputs and partition output or internal algorithm steps, testing parity.
- [A tile or GPU dispatch itself exceeds the target] → measure representative worst-case parameters; reduce work granularity; an unmet target blocks completion, and a poll alone is not timing evidence.
- [Cancellation races with completion or preview handoff] → explicit ownership and deterministic synchronization tests guard publication and reuse.
- [Performance cost from polling] → poll per bounded chunk, not per sample; compare successful results against existing oracles.

## Execution surfaces and publication

Menu, Last Filter and Gallery commits use `runCancellableJob`, with a bridge to signal the worker and poll progress; Cancel and Escape wait for the worker to stop and then restore the pre-preview presentation. Filter Gallery stacks share cancellation across stages. Ordinary section and canvas previews, layer-mask and Quick Mask filtering, and Smart Object preview/evaluation currently include synchronous paths. Move long work on each of these surfaces to a staged worker with an owned token and a UI cancellation or supersession signal; do not mutate a live document on that worker. Smart Filter stack changes and derived composites must remain staged until success. Layered documents with on-demand composites rebuild visible tiles after publication instead of staging a full-canvas picture. The Gallery and bottom preview pane run the bounded Smart Filter proxy on their worker, preserving cached-chain reuse and the unavailable preview state. A stale document identity or cancellation after filtering but before publication discards the entire staged result. Maintain the existing one-worker-at-a-time preview contract. Closing or replacing a document cancels its preview, Gallery and commit jobs and hands their workers to an existing background reaper. Replacement work can itself be cancelled while waiting for retirement. The application starts the reaper before admitting filter workers.


Adaptive Wide Angle's specialized workspace also has long solve, viewport, loupe, geometry and inverse-hit-test paths. Its worker keeps an immutable source and parameter snapshot with a session generation. An edit cancels the previous solve and coalesces the latest request; its result becomes visible only if the session and generation still match. One scheduler owns at most one solve or render worker at a time; it cancels obsolete work and retains the latest pending solve, viewport and loupe requests, serving the solve first, then the current viewport, then the latest loupe. Viewport and loupe results publish only for the matching displayed warp, origin, zoom and size. Mesh, constraints and hit testing must use the same warp generation as the image; while that generation is unavailable, gate new affected interactions rather than mix states. An already active handle drag retains its latest pointer position and release; apply the coalesced movement against the matching displayed warp when the solve completes, so no final drag update is lost. Preview-off uses the source without repeatedly solving an identity warp. Accept first applies any queued layer-space drag release resolved against the matching displayed warp, then records those latest edited parameters even if its solve has not completed; cancel, close or replacement invalidates pending work. Existing constraint storage and settings round trips remain unchanged.

Vanishing Point snapshots dirty pixel crops and plane state in bounded steps, then composes the frozen snapshot on a worker. It keeps the displayed image until the latest matching dirty rectangle has been merged against that image and the revision still matches. Merge work keeps an immutable full frame and can be superseded, with pending dirty areas coalesced. The full-frame copy uses additional memory and may affect throughput during continuous edits. Measure it alongside source preparation, pending gesture handling, and publication. The staged acceptance path keeps the existing full-footprint Heal math, including its boundary and ordered solve.

Lens Correction and Liquify keep the last matching viewport while a newer request is prepared. Liquify node blocks are shared between snapshots and only edited blocks are copied. The optional grid and backdrop use separate workers and stale backdrop results are dropped. Picture Frame presets and common preview pads render on workers as well. A cold embedded Smart Object source can require PSD decoding before filtering. The same token reaches compressed input, native samples, mode normalization, color profiles and source-cache publication so cancelling while loading can discard the source.

## Timing evidence

Measure cancellation-to-worker-exit and cancellation-to-restored UI separately, with warmup, sample count, image dimensions, parameters, hardware, effective backend and observed distribution. Include Gaussian radius 50 on 24 MP, high-quality Radial Blur, Lens Blur with a large radius, a seeded ported artistic filter, a multi-stage Gallery stack, masked output, and a GPU-supported filter. Cancel during setup, kernel passes and postprocessing using synchronization points, not fixed sleeps. Record and test the selected backend. If cancellable jobs route to CPU, verify and measure that fallback; actual GPU timing is required only for cancellable GPU dispatches retained by the implementation. Report an unavailable required backend as unverified, never as a pass. Any failed measurement or uncovered execution path blocks completion. Add cases for any other slower paths discovered by the kernel audit.

Inventory every filter dispatch and execution family, including native and ported algorithms, setup, passes and postprocessing. Map each path to a deterministic cancellation check that proves its work stops after a signal. Record any path not covered; an uncovered long path blocks completion.

Deterministic tests use a test-only, token-keyed one-shot hook at an actual cancellation checkpoint: notify the test, pause that worker, cancel, then release and join; a counter records if that same worker enters its guarded work after cancellation. A separate seed-lock seam notifies only after a failed acquisition; the test keeps the holder locked until the cancelled waiter exits. A holder-cancellation test observes the reset before unlocking, so another seeded job cannot mask a leak. Hooks must not intercept unrelated parallel jobs, and cleanup must release a paused worker on failure. Capture the token before Rayon fan-out rather than reading thread-local state in a worker.

GUI preview tests use an independently timed watchdog and a test-only thread-safe hold identifier/release function, so a regression that blocks Qt's event loop cannot hang the suite. Hold identifiers remain unique and valid for concurrent, repeated release after the view or job is removed; release is idempotent and never accesses a destroyed QObject. Cancellation assertions include removal of the canvas preview overlay.

For the ignored engine profile, an opt-in profiling probe observes entry and exit of a named work stage without pausing its computation, and the profiling thread requests cancellation while that stage is active and timestamps the request. The harness bounds completion with a channel timeout; it reports the observed join time as an upper bound and never treats an unavailable stage as a pass. UI-triggered timing is measured separately.

### Specialized workspace stage measurements

The opt-in `PICTURA_PROFILE_FILTER_WORKSPACES` trace records the elapsed
nanoseconds of a real operation on its executing thread. Each record identifies
the stage and a relevant count where available. The merge record names the base
and dirty patch byte counts, the allocated output byte count, and whether the
copy completed, failed or was cancelled. These counts describe image buffers.
Peak process RSS requires a separate measurement.
The preview-presentation probe covers full frames and merged patches after
their snapshot is accepted for display.

Trace logging occurs after measuring the stage, and runs with tracing disabled
remain suitable for cancellation timing. Trace timers do not pause, cancel or
schedule work.

Use the GUI scenarios to exercise dense Adaptive Wide Angle constraints
(overlay assembly, viewport paint, Detail paint, and file save/load) and a
deep Vanishing Point family (grid lookup and conversion, grid paint, hit and
cycle, plane drag, marquee/Transform and Brush/Stamp input, eyedropper, float
drop, stroke release and full-frame dirty-patch merge). Because Qt services
interleaved paints and requests, counts vary with coalescing. Confirm required
stages appeared, retain the counts, discard one warmup, then record three
independent runs. Use the same dimensions, plane depth, constraints, brush
settings and patch limits when comparing runs. Use a representative native
display and log platform and hardware with results.

A synchronous operation's elapsed time is evidence about UI occupation. It
provides no cancel-request timestamp or worker exit timestamp. Keep the 100 ms
worker and restored-UI checks in the existing cancellation plan. Any unmeasured
stages, unavailable backend or failed threshold still leave #945 open.

Run the Qt Test driver directly from a built tree so it inherits the native
display environment. The CTest registrations select the offscreen backend.

```sh
PICTURA_PROFILE_FILTER_WORKSPACES=1 path/to/tst_driver_filters --suite tst_adaptive_wide_angle profileDenseConstraintStages -maxwarnings 0
PICTURA_PROFILE_FILTER_WORKSPACES=1 path/to/tst_driver_filters --suite tst_vanishing_point_retouch profileWorkspaceStages -maxwarnings 0
```

The AWA fixture uses a 1600 × 1200 RGB8 document with Preview off and 128
horizontal constraints. Retain the `awa-viewport-constraints`,
`awa-detail-overlay`, `awa-detail-draw`, `awa-constraint-save`, and
`awa-constraint-load` records. For the overlay records use the samples
whose count is 128.

The VP fixture uses a 6000 × 4000 RGB8 document with 32 related planes and
one root, a 24 px grid, a 120 × 120 floating selection with Heal On, and
96 px Brush and 32 px Stamp strokes. Retain the `vp-grid-prepare` (nonzero
count), `vp-grid-draw` (count 33), `vp-plane-hit`, `vp-plane-cycle`,
`vp-plane-press`, `vp-plane-drag`, `vp-select-plane`, `vp-tool-press`,
`vp-tool-drag`, `vp-tool-release`, `vp-eyedropper`, `vp-drop-float`,
`vp-preview-merge`, and `vp-preview-publish` records. The tool value uses
the workspace's existing order (2 Marquee, 3 Stamp, 4 Brush, 5 Transform).
For merge, retain the input and output sizes, and use the dirty patch sizes to
compare equivalent completed copies. Report failed and cancelled copies
separately. A completed copy may still be superseded before publication. For repeated events retain the per-run maximum as
well as the sample count. Record CPU model, logical threads, RAM, Qt
version, QPA platform and device pixel ratio.

### Stage-active cancellation and recovery

A dedicated, opt-in case arms one named stage in an isolated test process.
For synchronous workspace stages, the stage scope queues Escape on the dialog
while that scope is active. The pending event can run after the UI call
returns. Clock request-to-handler, then wait for the previous document's
canvas to repaint and a benign posted input to reach it. This measurement
includes the synchronous Qt dispatch delay and has no worker number. File I/O
already in progress and an already-publishing UI operation may finish before
Escape. The fixture asserts preserved live document state when the workspace
closes; it cannot promise rollback of a settings file after Save.

For worker stages, bind the probe to the intended worker token before the work
starts. The named checkpoint must prove positive completed work. Timestamp
and signal the real token at that checkpoint without holding the worker;
independently observe job exit and schedule the normal GUI cleanup.
A completion observed by join/reap is an upper bound and worker function
return is a separate observation. For the C++ preview merge, use the existing
per-block cancel flag after a full copy chunk. For a selection, sample inside
writeback after a blended row. Layer-mask source conversion (when conversion
is required) and retained-mask writeback are separately named stages.
An unavailable checkpoint, unobserved cancellation, skipped fixture,
stale result or out-of-budget measured recovery fails the evidence.

Use `per-tile-filter-cancellation` as the active change. Native samples still
need one warmup, three recorded repetitions and the hardware/backend fields
from the existing procedure. Record stage-owned timing independently from
end-to-end dispatch, recovery, and document-state assertions.

| Case | Named stage or positive-work checkpoint | Trigger |
| --- | --- | --- |
| AWA synchronous | Each of `awa-viewport-constraints`, `awa-detail-overlay`, `awa-detail-draw`, `awa-constraint-save`, `awa-constraint-load` | Dense constraint load, pointer move or settings operation in a separate dialog |
| AWA source | `awa-viewport/awa-source` | Open on an embedded Smart Object and pack the resolved source |
| AWA solve | `awa-solve/awa-fine` and `awa-solve/awa-solve` | Load the dense constraint set with Preview on |
| AWA view and Detail | `awa-viewport/awa-workspace-band` and `awa-detail/awa-workspace-band` | Repaint viewport and move pointer after a displayed warp |
| AWA geometry and inverse hit | `awa-viewport/awa-geometry` `awa-hit/awa-inverse` and `awa-selection/awa-selection` | Rebuild dense constraints, request inverse mapping and request selection near a constraint |
| VP synchronous | Each of `vp-grid-prepare`, `vp-grid-draw`, `vp-plane-hit`, `vp-plane-cycle`, `vp-plane-press`, `vp-plane-drag`, `vp-select-plane`, `vp-eyedropper`, `vp-preview-capture`, `vp-preview-publish` | Present deep plane family, plane edit, retouch, and dirty preview |
| VP synchronous tools | `vp-tool-press`, `vp-tool-drag`, `vp-tool-release` for Marquee, Stamp, Brush and Transform | Tool gesture in a ready dialog; identify tool on each sample |
| VP open | `vp-open/vp-layer-source` and `vp-open/vp-backdrop-band` | Open a layered fixture and pack source/composite backdrop |
| VP dirty preview and accept | `vp-preview/vp-snapshot-copy`, `vp-preview/vp-view` `vp-finish/vp-grid-lines` and `vp-finish/vp-map-root` | Dirty preview copy/compose and accept with Render Grids. Use 144 related planes for the ancestry checkpoint. |
| VP float drop | `vp-float-edit/vp-heal-sweep` | Switch tools on the same fully prepared 120 × 120 Heal On float. The actual solver supplies the positive-work checkpoint. |
| VP patch merge | `vp-preview-merge` | Cancel after a copied block in the dirty merge worker |
| Selection output | `filter-commit/mask-blend` | Commit over a feathered selection, after staged output rows |
| Layer-mask target | `filter-commit/mask-target-convert` and `filter-commit/mask-target-write` | Apply to a partial retained mask; run independent conversion and writeback cases |

For each row, record the named stage and the positive-work count where
applicable. A missed named stage is a failed profile, even if opening or
cancelling the dialog separately succeeds. The native procedure runs each
case four times per backend (one warmup and three measured samples).

Run the complete stage-active matrix with the native display environment
and an existing optimized, test-enabled build:

```sh
QT_QPA_PLATFORM=xcb bash scripts/profile-filter-stage-cancellation.sh path/to/tst_driver_filters path/to/945-native-evidence
```

Set `QT_QPA_PLATFORM` to the actual native backend. The script runs only
tests, starts a separate process for each repetition, keeps each exit status
and log, and continues collecting evidence if an individual case fails.
In the worker rows, the probe itself requests cancellation at the checkpoint.
The ensuing Qt Escape is cleanup where the dialog is still open. If the
workspace already rejected due to worker refusal, the dispatch field is
`-1` and the paint/input sample still has to pass. Time attributed to the
observed worker exit can include the polling delay or background retirement.
The 100 ms check includes that conservative upper bound.

The ordinary AWA layer-source route shares color planes. The AWA source
checkpoint applies to Smart Object source materialization. A synchronous
stage never measures in-flight cancellation. The retained-mask cases are
distinct from Quick Mask and do not supply timing evidence for it.

### Staged Vanishing Point float compositing

The native fixture on `a72b0f126` queued Escape during the tool switch and
observed about 118 ms before dispatch and 159–162 ms to recovered input and
paint. The GUI thread ran family mapping, the cropped pixel undo capture,
rasterization and three ordered 300-sweep Heal solves under the session lock.
The ensuing whole-frame invalidation schedules bounded preview capture.

Use the existing Vanishing Point lifecycle slot pattern for one mutually
exclusive float operation. Move the workspace session and its edit stamp into
the worker without copying its entire canvas on the GUI thread. Keep displaying
the last workspace frame while the worker is pending. Cancel, Escape and
document close keep their existing meaning. The worker's cancellable float
composite uses the same projected footprint, undo crop, one-pixel border,
Gauss–Seidel order and rounding. The owned editor may be discarded on
cancellation, including after a partial write. Publish its completed session
as a unit only while the matching slot, document stamp and token remain
current, then resume preview scheduling. The preview retains the existing
full-frame dirty rule where required by the float state change.

Tool switch, Deselect, Paste over a float, off-float Marquee and Alt-copy
run the existing editor action on that worker. Capture the requested clipboard
pixels before starting the replacement. Brush and Stamp with a restored float
first stage the exact drop and then resume the existing stroke press. A
plain drag on the float and setup with no float still use the ordinary path.
The GUI admits a pending pointer gesture only once, buffers its movement and
release in order, and resumes it after a successful install. The release
ends input capture and replay. A temporary X zoom release is deferred until
the accepted pointer coordinates have been replayed. Cancellation clears both
the queued gesture and its temporary zoom state. Conflicting workspace
commands wait while the editor is detached. Acceptance continues
through the existing, separately cancellable finish path. Undo and redo retain
the prior action semantics, including the drop Undo step and the separately
recorded resumed gesture, where present. Cancel clears deferred input and no
worker touches the live document.

The former synchronous `vp-drop-float` trace marks submission after this
change. The native cancellation fixture keeps the same document, planes,
120 × 120 float and Heal On setting and observes cancellation during
`vp-heal-sweep` on the actual drop worker. Report worker and restored UI times
under the existing 100 ms limits.
