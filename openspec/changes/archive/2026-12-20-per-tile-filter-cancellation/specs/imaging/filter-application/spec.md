# Spec Delta

## ADDED Requirements

### Requirement: Long filter work is cancellable

Long filter computations SHALL observe a cancellation token at bounded tile or equivalent work boundaries, including multi-stage and GPU-backed work. The target latency from cancellation to termination of filter work SHALL be at most 100 ms. Cancelled work SHALL discard incomplete results and SHALL NOT alter the document, selection, history, or dirty state. Uncancelled results SHALL retain the existing filter output, mask, apron and alpha behavior.

#### Scenario: Cancellation stops a filter [filter_cancel_work]
- **WHEN** cancellation is requested while a long filter is processing
- **THEN** the worker stops at a work boundary and reports cancellation without publishing partial output

#### Scenario: Cancelled commit preserves document [filter_cancel_commit]
- **WHEN** a staged filter commit is cancelled while processing
- **THEN** the document, selection, history, and dirty state remain unchanged

#### Scenario: Superseded preview stops [filter_cancel_preview]
- **WHEN** a new exact preview supersedes one in progress
- **THEN** the old computation stops and only the latest preview can be presented

#### Scenario: Matching preview is reused [filter_cancel_reuse]
- **WHEN** a commit takes over a matching running exact preview
- **THEN** the preview continues under the commit's cancellation ownership and its result is reused

#### Scenario: A matching Quick Mask preview is reused [filter_cancel_quick_reuse]
- **WHEN** a Quick Mask commit matches a running or completed exact preview's filter parameters, mask source, selection and history
- **THEN** the commit reuses the filtered coverage as one history state, and cancellation of a transferred worker restores the pre-preview mask

#### Scenario: A Smart Filter commit stages only retained composites [filter_cancel_smart_retained_composite]
- **WHEN** a Smart Filter is committed to a layered document whose composite is generated on demand
- **THEN** the commit installs the filter and history without building a full-canvas composite, and display tiles render from the installed filter

#### Scenario: Off-canvas Smart Filter work uses the full source [filter_cancel_smart_crop]
- **WHEN** Puppet Warp follows a cached Smart Filter prefix on a partly off-canvas layer, or its result is cancelled while being cropped to the canvas
- **THEN** the uncancelled result SHALL match a fresh full-source render and the cancelled crop SHALL stop at a bounded work boundary without publishing a partial result

#### Scenario: Successful output is preserved [filter_cancel_parity]
- **WHEN** filters complete without cancellation
- **THEN** their output, selection masking, apron and alpha behavior equal the existing results

#### Scenario: Cancellation latency target [filter_cancel_latency]
- **WHEN** cancellation is requested during representative long filter work on the selected backend, including actual GPU dispatch when cancellable GPU work is retained
- **THEN** the filter worker terminates within the 100 ms target on the measured system

#### Scenario: Profile Adaptive Wide Angle workspace stages [filter_awa_profile]
- **WHEN** an opt-in profile exercises a dense constraint set in the main view and Detail and saves and loads that set
- **THEN** the profile SHALL report distinct UI-thread durations for main-view constraint drawing, Detail overlay preparation and drawing, and constraint save and load

#### Scenario: Profile Vanishing Point workspace stages [filter_vp_profile]
- **WHEN** an opt-in profile exercises a deep plane family, plane interaction and live retouch, and displays a dirty preview update
- **THEN** the profile SHALL report distinct durations for grid lookup and preparation, grid drawing, plane and retouch input, and worker preview merge, with the merge outcome and image-buffer sizes

#### Scenario: Count only presented Vanishing Point frames [filter_vp_profile_publish]
- **WHEN** Vanishing Point profiles the presentation of full frames and merged dirty patches
- **THEN** the presentation scope SHALL run only after the snapshot is accepted and SHALL cover both paths

#### Scenario: Cancellation is submitted during a synchronous workspace stage [filter_workspace_queued_cancel]
- **WHEN** a scoped measurement queues Cancel during a synchronous Adaptive Wide Angle or Vanishing Point workspace operation
- **THEN** it SHALL record submission, Qt dispatch and recovery after restored painting and input dispatch, including time spent waiting for the UI thread, and SHALL report no in-flight worker-cancellation result for that operation

#### Scenario: Cancellation is requested at an active workspace worker checkpoint [filter_workspace_worker_cancel]
- **WHEN** a scoped measurement reaches a checkpoint after actual work in a named Adaptive Wide Angle or Vanishing Point worker stage
- **THEN** it SHALL record the cancellation request, worker termination observation and restored presentation, and verify that the cancelled operation did not commit document state

#### Scenario: A Vanishing Point float drop preserves the exact edit and Undo [filter_vp_float_drop_exact]
- **WHEN** a tool switch puts down a floating selection with Heal enabled
- **THEN** the worker SHALL keep the existing Heal footprint, border samples and ordered solve, and the workspace SHALL publish pixels and exactly one drop undo step together before enabling the new tool

#### Scenario: Vanishing Point implicit float compositing uses the same worker [filter_vp_float_drop_implicit]
- **WHEN** Deselect, replacement Paste, an off-float Marquee press, Alt-cloning a float or a Brush or Stamp press composites an existing float
- **THEN** the workspace SHALL use the same staged operation, retain accepted pointer moves and release until a pending gesture can continue, and preserve each action's existing float, pixel and undo semantics

#### Scenario: Vanishing Point replays only the accepted float gesture [filter_vp_float_input_lifecycle]
- **WHEN** a pending float gesture receives an X release, a pointer release, or subsequent hover movement
- **THEN** the workspace SHALL replay only the accepted gesture with its original zoom, restore temporary zoom after replay, and discard deferred input and temporary zoom on workspace cancellation

#### Scenario: Cancelling or superseding a Vanishing Point float edit discards its staged state [filter_vp_float_drop_cancel]
- **WHEN** Escape, Cancel, close or a changed document identity invalidates a pending float operation
- **THEN** the operation SHALL stop at a work boundary, and its pixels, planes, float, or undo step SHALL NOT be published into the document or any replacement workspace

#### Scenario: Cancellation interrupts staged masked output [filter_masked_output_cancel]
- **WHEN** a scoped filter commit measurement has written part of the output under selection coverage or has begun transferring a retained layer mask
- **THEN** it SHALL cancel at that work boundary, record cancellation-to-termination and cancellation-to-recovery durations, and leave the document, mask, selection, history and dirty state unchanged

#### Scenario: Collect workspace measurements on representative hardware [filter_workspace_native]
- **WHEN** the workspace profiles run on a representative native display
- **THEN** the evidence SHALL identify the fixture, machine and platform and report repeated stage measurements separately from worker cancellation and UI restoration evidence

#### Scenario: User cancels a long commit [filter_cancel_ui]
- **WHEN** a long menu or Gallery commit is cancelled with the Cancel button or Escape
- **THEN** the worker stops and the pre-filter presentation, document and history are restored

#### Scenario: Synchronous filter surfaces are cancellable [filter_cancel_surfaces]
- **WHEN** long work is cancelled or superseded during an ordinary preview, layer-mask or Quick Mask filter, or Smart Object filter evaluation
- **THEN** it stops without publishing partial pixels or history

#### Scenario: Cancellation wins before publication [filter_cancel_before_publish]
- **WHEN** a completed staged filter is cancelled before its result is published
- **THEN** the completed result is discarded and the document and history remain unchanged

#### Scenario: Stale handoff is discarded [filter_cancel_stale_handoff]
- **WHEN** the document changes while a matching preview is transferred to a commit
- **THEN** the old result is not installed into the new document state
