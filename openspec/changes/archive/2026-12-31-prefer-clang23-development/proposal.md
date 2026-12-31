## Why

Local Linux measurements in #2065 favor Clang 23 for optimized development builds. A fresh build should benefit when that compiler is installed, while existing builds keep their selected toolchain. Running the Qt suite with this configuration also exposed a dangling test callback and contention in three timed suites.

## What Changes

- Prefer Clang 23 for fresh optimized native Linux development builds and document explicit GCC selection.
- Exercise the default PCH path in a separate Linux PR job alongside GCC without PCH.
- Limit the preferences observer lifetime and isolate the three load-sensitive suites during CTest.

## Capabilities

### New Capabilities

### Modified Capabilities

- `meta/build-performance` adds compiler selection and CI coverage.
- `verification/qt-test-harness` adds safe observer lifetime and scheduling constraints.

## Impact

CMake, contributor guidance, CI and Qt tests change. Clang 23 is optional locally and installed in its CI job. Packaging and application behavior stay unchanged.
