# Spec Delta

## ADDED Requirements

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
