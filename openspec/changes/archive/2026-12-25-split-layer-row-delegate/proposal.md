# Proposal

## Why

The Layers panel spreads row painting, geometry and inline editing across three files. A shared private header exposes those details even to unrelated consumers, while tree drag/drop shares the model header (#1857).

## What Changes

- Collect the delegate implementation under its own module and separate the tree view from the row model.
- Replace external includes of the private header with direct dependencies.
- Move a cohesive group of panel methods out of layers_panel.cpp and reduce its file-size allowance.

## Capabilities

### New Capabilities

None. This refactor preserves behavior and uses `skip_specs: true`.

### Modified Capabilities

None. Existing `ui/layers-panel` requirements continue to apply.

## Impact

Changes affect C++ panel sources, their consumers in the shell and Qt tests, CMake registration and the size allowlist. Existing test hooks stay in place for #1343 and #359. There are no new dependencies or engine changes.
