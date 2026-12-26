## Why

Qt Test cases can grow the C++ test interface even as legacy self-test checks
are retired. Issue #359 calls for a measurable ceiling on header hooks.

## What Changes

- Count literal `ForTest` occurrences in production shell headers and reject growth.
- Apply the guard locally and in CI and document the preferred observation paths.

## Capabilities

### Modified Capabilities

- `verification/qt-test-harness` gains a separate header hook budget.

## Impact

Only verification scripts and contributor guidance change. Existing GUI suites,
shell APIs and application behavior stay intact.
