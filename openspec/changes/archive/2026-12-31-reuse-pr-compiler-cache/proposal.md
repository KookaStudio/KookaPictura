## Why

Repeated builds on a pull request redo Rust and C++ work after a cache miss. Current measurements can hide a lost statistics snapshot behind zero hits.

## What Changes

- Keep the GCC job and reuse compatible compiler objects from master.
- Allow trusted same-repository pull requests to save compiler objects for later runs on their own ref. Keep full build-tree and Cargo saves restricted to master.
- Collect language-level statistics before CTest, report cache pressure and remove only closed pull requests' own entries.

## Capabilities

### New Capabilities

### Modified Capabilities

- `meta/ci-build-tree-cache` adds compiler-object reuse, reporting and cleanup alongside the existing build-tree policy.

## Impact

Linux CI, maintenance workflows, supporting scripts and contributor guidance change. No new dependencies or application behavior changes.
