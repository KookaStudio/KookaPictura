## Why

The macOS workflow builds only the Apple Silicon DMG, so nothing shows that
the application still builds, packages, and runs natively on an Intel Mac
(#1894). Publishing an Intel DMG (#705) needs a verified native build first.

## What Changes

- The macOS workflow builds the bundle and DMG on both `macos-15` (arm64) and
  `macos-26-intel` (x86_64) from one matrix job, reusing the
  `.github/actions/macos-bundle` composite action.
- The Intel leg packs `KookaPictura-<version>-macOS-x86_64.dmg` and keeps it as
  the `macos-x86_64` workflow artifact. The Apple Silicon DMG and artifact keep
  their names.
- The mounted-DMG check of each leg verifies the executable's architecture slice
  and its macOS 13.0 deployment target, then runs the existing headless
  self-test with the runner's Qt and dynamic-library paths cleared.
- The release upload still publishes only the Apple Silicon DMG, and an Intel
  failure does not hold it back. Publishing the Intel DMG remains #705.

## Capabilities

### Modified Capabilities

- `meta/macos-release-build`: the toolchain and architecture requirements cover
  the native Intel build. A new requirement defines the Intel artifact and its
  checks.

## Impact

- `.github/workflows/macos.yml` (the matrix, the DMG name, mounted-DMG
  checks, and the upload condition).
- `DEVELOPING.md`, in the macOS packages section.
