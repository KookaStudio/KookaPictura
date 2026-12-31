## Why

The standalone renderer and workspace test suites build different feature sets sequentially. Issue #2073 targets elapsed time while preserving both checks and making crate compilation costs visible.

## What Changes

- Run independent nextest jobs with distinct caches, JUnit and build timings. Keep the required `test` result.
- Optimize compression dependencies only under the test profile and reuse prepared selection fixtures in tests.

## Capabilities

### New Capabilities

### Modified Capabilities

- `verification/verification-harness` changes the renderer ordering, test evidence and performance checks.

## Impact

Linux CI, development guidance, the Cargo test profile and selection test setup change. No new dependencies or product behavior changes.
