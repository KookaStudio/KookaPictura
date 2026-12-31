## Why

Qt test execution follows an expensive build on one runner. Issue #2071 targets elapsed time through the last CTest entry while retaining full coverage and one compilation.

## What Changes

- Build the Qt runtime once and distribute timed CTest entries across four standard Linux runners.
- Keep one required qt-headless result, merged reporting and success-only master cache publication.

## Capabilities

### New Capabilities

### Modified Capabilities

- `verification/test-reporting` adds distributed execution to the shared Qt executor.
- `meta/ci-build-tree-cache` separates build and publication across the Qt pipeline.

## Impact

Linux CI, runner minutes, short-lived artifacts, test tooling and contributor guidance change. Local invocations remain unchanged.
