# Tasks

## 1. Tests

- [x] 1.1 Write the automated tests named in test-plan.md for cancellation, document atomicity, supersession, preview handoff, and successful parity.
- [ ] 1.2 Write an ignored profiling harness to measure cancellation-to-worker-exit for representative long CPU and GPU cases.

- [x] 1.3 Write Qt tests for Cancel, Escape, preview, mask and Smart Filter surfaces, update the former synchronous-mask Qt test to require worker execution, and write render parity and publication/handoff race tests named in the plan.

- [x] 1.4 Add opt-in workspace stage traces and deterministic Qt exercises for Adaptive Wide Angle and Vanishing Point.
- [ ] 1.5 Collect representative native measurements for the specialized workspace scenarios.

- [x] 1.6 Add opt-in stage-active cancellation and recovery cases for AWA, Vanishing Point and masked output.

- [x] 1.7 Stage all Vanishing Point float composites behind one cancellable worker transition and test exact output, implicit continuations, cancellation and staleness.

## 2. Cancellation

- [ ] 2.1 Propagate cancellation ownership through preview, commit, and matching-preview handoff; verify the worker lifecycle tests.
- [ ] 2.2 Record an inventory mapping every filter dispatch, execution family and stage to deterministic cancellation checks; add bounded checks to native and ported kernels, parallel work, setup and postprocessing. Any uncovered long path blocks completion.
- [ ] 2.3 Stage synchronous preview, mask, Quick Mask and Smart Filter work, and wire Cancel/Escape through the cancellable job UI; verify the surface and UI tests.
- [ ] 2.4 Guard cancellation and document identity at publication and handoff; verify deterministic race tests.
- [ ] 2.5 Bound GPU work or select a cancellable CPU route; verify backend selection, parity and the cancellation harness; require GPU timing if cancellable GPU dispatches remain.

## 3. Integration

- [ ] 3.1 Review ROADMAP.md and PARITY.md, update feature coverage, archive the change, and verify all scenarios and the 100 ms target using the plan; a failed timing measurement or unavailable required backend blocks completion.
