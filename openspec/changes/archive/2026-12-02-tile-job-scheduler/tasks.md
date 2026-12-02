# Tasks

## 1. Scenario coverage

- [x] 1.1 Add scheduler tests for completed batch weights, pre-cancellation,
  mid-batch cancellation, and joining in-flight work.
- [x] 1.2 Add a deterministic mid-strip layer transform check. Retain the
  existing progress and dense resampler comparison. Check the selection
  resampler returns no mask when cancelled.

## 2. Implement the scheduler and first production caller

- [x] 2.1 Run bounded batches through the existing Rayon pool and JobProgress.
- [x] 2.2 Route tiled resampling through the scheduler and unwind cancelled
  planes without changing successful output or the public selection API.
- [x] 2.3 Update the roadmap and archive the change for source handoff.
