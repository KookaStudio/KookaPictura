# Proposal

## Why

Free Transform already works a strip at a time, but cancellation currently
lets every dispatched row task finish the entire strip width and can leave
the plane builder walking later strips. ARCH-013 calls for a tile job
scheduler that reports progress and honors cancellation.

## What Changes

- Run bounded batches of CPU tile work on the existing Rayon pool, carrying the
  parent job's progress and cancellation token into the batch.
- Use the scheduler for the tiled Free Transform resampler. Stop at block
  boundaries, unwind staged planes on cancellation, and keep successful
  resampling and the existing job presentation.
- Keep filter worker adoption and the ARCH-013 filter latency target with #945.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `document/long-operation-progress` gains requirements for batched tile
  execution and Free Transform's block-granular cancellation.

## Impact

The Rust render scheduler and Free Transform resampling paths, including their
existing callers for layer masks, native-depth data, and selection masks. Uses
the existing job token and Rayon dependency.
