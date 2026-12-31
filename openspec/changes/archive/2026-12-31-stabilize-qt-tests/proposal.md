## Why

Qt test runs exposed a history callback that outlives its local counter and three timed suites that are sensitive to competing CPU load.

## What Changes

- Limit the preferences observer lifetime to the test case.
- Run the three load-sensitive suites individually without extending deadlines.

## Capabilities

### New Capabilities

### Modified Capabilities

- `verification/qt-test-harness` adds observer lifetime and scheduling constraints.

## Impact

Qt tests, CTest scheduling and CI checks change. Application behavior stays unchanged.
