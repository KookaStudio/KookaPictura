## Why

The workspace test build compiles a normal app library for two integration tests that import only paint APIs. CI also needs enough evidence to distinguish the cost of the Qt bridge build script from Rust compilation when evaluating #2080.

## What Changes

- Move the two scripted pattern cases unchanged into the paint crate and check the workspace JUnit report for both.
- Trial a lower test optimization level for the app alone.
- Report bridge build evidence from existing workspace outputs and document the conditions for safe reuse.

## Capabilities

### New Capabilities

### Modified Capabilities

- `meta/build-performance` adds test ownership and bridge measurement requirements.

## Impact

Cargo test configuration, integration test location, workspace CI and contributor guidance change. Production code, build scripts, dependencies, golden data and non-test profiles stay unchanged.
