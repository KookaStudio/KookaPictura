## Why

Issue #494 identifies a missing architecture contract. Readers following build
dependencies encounter a missing file and conflicting identifiers.

## What Changes

- Author ARCH-014 from the build manifests and Linux release workflows.
- Repair the corpus references and record the unassigned ARCH-012 slot.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `meta/documentation-corpus` requires a traceable build and packaging contract.

## Impact

Documentation only. Build outputs, package permissions and release jobs stay unchanged.
