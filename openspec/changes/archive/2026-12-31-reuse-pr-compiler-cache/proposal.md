## Why

Repeated builds on a pull request redo Rust and C++ work after a cache miss. The Clang 23 job also lacks a regular master run to supply reusable objects. Current measurements can hide a lost statistics snapshot behind zero hits.

## What Changes

- Warm Clang 23 with PCH on master alongside existing GCC coverage.
- Allow trusted same-repository pull requests to save compiler objects for later runs on their own ref. Keep full build-tree and Cargo saves restricted to master.
- Collect language-level statistics before CTest, report cache pressure and remove only closed pull requests' own entries.

## Capabilities

### New Capabilities

### Modified Capabilities

- `meta/ci-build-tree-cache` adds compiler-object reuse, reporting and cleanup alongside the existing build-tree policy.

## Impact

Linux CI, maintenance workflows, supporting scripts and contributor guidance change. No new dependencies or application behavior changes.
