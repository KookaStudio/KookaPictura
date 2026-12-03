# Proposal

## Why

Cancelling a long filter currently discards its result but leaves the worker computing, delaying a replacement preview and consuming resources. ARCH-013 targets cancellation latency of at most 100 ms.

## What Changes

- Carry cancellation through filter work and check it at bounded work boundaries, including multi-stage filters and CPU/GPU execution.
- Stop superseded or cancelled preview and commit work, preserve reuse of a matching preview, and discard incomplete results without changing the document or history.
- Verify unchanged successful output and measure worker cancellation latency against the 100 ms target.
- Stage Vanishing Point float compositing on a cancellable worker when a tool, selection action or gesture puts down the float or a copy.
- Add opt-in, stage-active cancellation and recovery samples for specialized workspaces and masked output.
- Add opt-in stage measurements and repeatable fixtures for Adaptive Wide Angle and Vanishing Point workspace operations that the filter-kernel and commit profiles do not reach.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `imaging/filter-application`: Add cancellation and atomic discard requirements for long filter work.
- `imaging/filter-dialog-preview`: Accept Cancel and Escape for commits and run long mask previews on a worker.

## Impact

Filter kernels, render dispatch and staged application, filter preview and commit workers, and their tests. No new dependencies are planned.
