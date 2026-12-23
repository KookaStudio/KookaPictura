## MODIFIED Requirements

### Requirement: The application builds and self-tests with the Apple toolchain

The application SHALL compile as a macOS application bundle with the Apple
toolchain (clang), natively for arm64 and for x86_64, and SHALL pass its
headless self-test on macOS. The build MUST NOT require an external Little CMS
library to be present on macOS: the vendored copy embedded through `lcms2-sys`
SHALL be linked statically, as on Windows.

#### Scenario: The application compiles on macOS

- **WHEN** the macOS build configures and compiles the C++ shell and the Rust
  static library
- **THEN** it completes without requiring a system Little CMS library, and
  produces `pictura.app`

#### Scenario: The self-test passes on macOS

- **WHEN** the deployed bundle's
  `pictura.app/Contents/MacOS/pictura --headless --self-test` is run
- **THEN** it exits 0 and prints `pictura self-test: SUMMARY passed=<n> failed=0`

### Requirement: Supported macOS versions and architecture

The published macOS artifact SHALL target Apple Silicon (arm64) and SHALL run
on macOS 13 or later, the floor of the bundled Qt 6.11. The bundle's
`Info.plist` SHALL declare `LSMinimumSystemVersion` 13.0. The workflow SHALL
also build a native Intel (x86_64) DMG with the same macOS 13 floor, but SHALL
NOT publish it as a release asset. macOS 12 and earlier are out of scope.

#### Scenario: The bundle declares its minimum OS

- **WHEN** the built bundle's `Info.plist` is inspected
- **THEN** `LSMinimumSystemVersion` is `13.0` and `CFBundleIdentifier` is set

#### Scenario: The DMG runs on a supported Mac

- **WHEN** the DMG is opened on an Apple Silicon Mac running macOS 13 or later
  and the application's `pictura --headless --self-test` is run
- **THEN** it exits 0 and prints `pictura self-test: SUMMARY passed=<n> failed=0`

## ADDED Requirements

### Requirement: An Intel DMG is built and verified alongside Apple Silicon

The macOS workflow SHALL build the bundle natively on an Intel (`x86_64`)
GitHub-hosted macOS runner with the same `macos-bundle` composite action as the
Apple Silicon build. It SHALL pack the bundle as
`KookaPictura-<version>-macOS-x86_64.dmg` and keep it as a workflow artifact
separate from the Apple Silicon one. From the mounted DMG, each build SHALL
verify that the executable contains its architecture's slice and a macOS 13.0
minimum deployment target, then pass the headless self-test with the runner's
Qt and dynamic-library paths cleared. The release upload SHALL publish only
the Apple Silicon DMG, and an Intel build failure SHALL NOT prevent that upload.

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

#### Scenario: Only the Apple Silicon DMG is published [intel-not-published]

- **WHEN** the workflow runs for a release tag, including when the Intel build fails
- **THEN** the release gains `KookaPictura-<version>-macOS.dmg` and no Intel DMG
