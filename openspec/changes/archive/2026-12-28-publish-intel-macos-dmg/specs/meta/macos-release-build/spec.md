## MODIFIED Requirements

### Requirement: macOS artifact is built for a release tag

The repository SHALL build and attach to each GitHub Release an Apple Silicon
artifact named `KookaPictura-<version>-macOS.dmg` and an Intel artifact named
`KookaPictura-<version>-macOS-x86_64.dmg`, where `<version>` is the release tag
without its leading `v`. The build SHALL start from the release
tag and SHALL NOT depend on artifacts produced by a `master` merge.

#### Scenario: A release is cut

- **WHEN** the release-please Release PR is merged and tag `vX.Y.Z` is created
- **THEN** the release gains `KookaPictura-X.Y.Z-macOS.dmg` and
  `KookaPictura-X.Y.Z-macOS-x86_64.dmg` as assets

#### Scenario: The build is re-run for an existing tag

- **WHEN** the macOS workflow is dispatched by hand for tag `vX.Y.Z`
- **THEN** it rebuilds and re-uploads both DMGs to the `vX.Y.Z` release,
  replacing any existing asset of the same name

### Requirement: Supported macOS versions and architecture

The published macOS artifacts SHALL target Apple Silicon (arm64) and Intel
(x86_64), and SHALL run on macOS 13 or later, the floor of the bundled Qt 6.11.
Each bundle's `Info.plist` SHALL declare `LSMinimumSystemVersion` 13.0. macOS 12
and earlier are out of scope.

#### Scenario: The bundle declares its minimum OS

- **WHEN** the built bundle's `Info.plist` is inspected
- **THEN** `LSMinimumSystemVersion` is `13.0` and `CFBundleIdentifier` is set

#### Scenario: The DMG runs on a supported Mac

- **WHEN** the DMG is opened on an Apple Silicon Mac running macOS 13 or later
  and the application's `pictura --headless --self-test` is run
- **THEN** it exits 0 and prints `pictura self-test: SUMMARY passed=<n> failed=0`

## REMOVED Requirements

### Requirement: An Intel DMG is built and verified alongside Apple Silicon

**Reason**: The Intel DMG is now a release asset.

**Migration**: Replaced by "An Intel DMG is built, verified and published
alongside Apple Silicon".

## ADDED Requirements

### Requirement: An Intel DMG is built, verified and published alongside Apple Silicon

The macOS workflow SHALL build the bundle natively on an Intel (`x86_64`)
GitHub-hosted macOS runner with the same `macos-bundle` composite action as the
Apple Silicon build. It SHALL pack the bundle as
`KookaPictura-<version>-macOS-x86_64.dmg` and keep it as a workflow artifact
separate from the Apple Silicon one. From the mounted DMG, each build SHALL
verify that the executable contains its architecture's slice and a macOS 13.0
minimum deployment target, then pass the headless self-test with the runner's
Qt and dynamic-library paths cleared. The release upload SHALL publish both DMGs,
and an Intel build failure SHALL NOT prevent the Apple Silicon upload.

#### Scenario: The dry run builds both architectures [intel-dry-run-artifacts]

- **WHEN** the release-please Release PR runs the macOS workflow
- **THEN** it builds on an Apple Silicon and an Intel runner and keeps
  `KookaPictura-<version>-macOS.dmg` and
  `KookaPictura-<version>-macOS-x86_64.dmg` as separately named workflow
  artifacts

#### Scenario: The Intel executable is x86_64 with a macOS 13 floor [intel-slice-and-minos]

- **WHEN** the Intel DMG is mounted and its `Kooka Pictura.app/Contents/MacOS/pictura`
  is inspected
- **THEN** `lipo -archs` lists `x86_64` and the load command reports a minimum
  macOS version of `13.0`

#### Scenario: The Intel DMG self-tests on the Intel runner [intel-mounted-selftest]

- **WHEN** the mounted Intel app runs `pictura --headless --self-test` with
  `QT_PLUGIN_PATH`, `QML2_IMPORT_PATH`, `DYLD_LIBRARY_PATH`, and
  `DYLD_FALLBACK_LIBRARY_PATH` unset
- **THEN** it prints `pictura self-test: SUMMARY passed=<n> failed=0` and its
  executable does not reference the runner's Qt

#### Scenario: Both DMGs are published [intel-published]

- **WHEN** the workflow runs for a release tag and both builds pass
- **THEN** the release gains `KookaPictura-<version>-macOS.dmg` and
  `KookaPictura-<version>-macOS-x86_64.dmg`

#### Scenario: An Intel failure keeps the Apple Silicon asset [intel-failure-isolated]

- **WHEN** the workflow runs for a release tag and the Intel build fails
- **THEN** the release still gains `KookaPictura-<version>-macOS.dmg`
