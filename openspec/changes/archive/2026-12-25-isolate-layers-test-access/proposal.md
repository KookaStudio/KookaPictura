## Why

#1343 identifies a public widget interface crowded with test drivers. Each new driver changes the production declaration and hides which calls belong to test code.

## What Changes

- Give Layers panel tests and the shipped self-test one explicit access header.
- Move the hooks and their definitions to that interface and protect the boundary with a source check.

## Capabilities

### New Capabilities

- `verification/layers-test-access` defines how checks access Layers panel internals.

### Modified Capabilities

None.

## Impact

C++ Layers panel, Qt Test and self-test callers, the shell source list and Rust build configuration checks. No change to editor behavior, dependencies or packaging.
