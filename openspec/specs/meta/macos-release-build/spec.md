# meta/macos-release-build Specification

## Purpose
Defines how the repository builds and publishes a macOS release artifact from a
release tag: an application bundle carrying the deployed Qt runtime, packed as
a DMG.

## Requirements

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

### Requirement: The bundle is a deployable macOS application

The macOS build SHALL produce an application bundle whose `Info.plist` declares
the bundle identifier, display name, executable name, the project version, the
application icon, and the minimum macOS version. The bundle SHALL contain the
executable under `Contents/MacOS/`, and `macdeployqt` SHALL embed the Qt
frameworks and plugins the application uses, including the `platforms` plugins,
into `Contents/Frameworks/` and `Contents/PlugIns/`.

#### Scenario: The bundle layout is complete

- **WHEN** the bundle build and `macdeployqt` finish
- **THEN** `pictura.app/Contents/MacOS/pictura`,
  `pictura.app/Contents/Info.plist`, and
  `pictura.app/Contents/Frameworks/QtCore.framework` exist

#### Scenario: The offscreen platform plugin is deployed

- **WHEN** `macdeployqt` finishes
- **THEN** `pictura.app/Contents/PlugIns/platforms/` contains the offscreen
  platform plugin needed by `--headless`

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

### Requirement: The DMG packages the bundle

The macOS workflow SHALL pack the deployed bundle into
`KookaPictura-<version>-macOS.dmg` with `create-dmg`, including an Applications
shortcut beside the app for drag-to-install. The workflow SHALL smoke-check
the deployed bundle before packing it and verify the shortcut on the mounted
DMG before retaining or publishing the artifact.

#### Scenario: The DMG contains the application

- **WHEN** the DMG is opened in Finder
- **THEN** `Kooka Pictura.app` and a shortcut to `/Applications` are available
  in the same window, and the bundle declares `Kooka Pictura` as its display name

#### Scenario: The smoke check runs before packing

- **WHEN** the workflow reaches the DMG step
- **THEN** the deployed bundle has already exited 0 from
  `--headless --self-test`

### Requirement: Signing and notarization are deferred

The macOS build MUST NOT require an Apple Developer certificate or notarization
credentials. It SHALL add all bundle resources, including the package-method
marker, before applying the app's ad-hoc signature. The workflow SHALL verify
the app with `codesign --verify --deep --strict` from the mounted DMG before
retaining the Release PR artifact or publishing a release asset. The DMG SHALL
remain unsigned, and `DEVELOPING.md` SHALL document the signing status and
first-launch Gatekeeper behavior.

#### Scenario: The build runs without signing secrets

- **WHEN** the macOS workflow runs without Apple signing secrets
- **THEN** the app in the mounted DMG contains the package marker and passes
  strict verification of its ad-hoc signature

#### Scenario: Packaging alters the signed bundle

- **WHEN** a resource is added to the signed app before it is packed into the DMG
- **THEN** the mounted-DMG signature check fails before the artifact can be
  retained or published

### Requirement: The macOS workflow keys off the release and can dry-run

The macOS workflow SHALL be callable by `release-please.yml` when a release is
created and runnable by hand for an existing tag. The release-please Release PR
SHALL run the same build as a dry run that keeps the DMG as a workflow artifact
instead of uploading it to a release; feature pull requests SHALL NOT run it.

#### Scenario: release-please triggers the build

- **WHEN** `release-please.yml` detects a created release
- **THEN** it calls the macOS workflow with the release tag

#### Scenario: The Release PR dry-runs

- **WHEN** the release-please Release PR is updated
- **THEN** the workflow builds the DMG, keeps it as a workflow artifact, and
  uploads nothing to a release

### Requirement: macOS packaging is documented

`DEVELOPING.md` SHALL document the macOS packaging flow: the artifact name, the
supported macOS version and architecture, how the workflow is triggered
(release, dispatch, Release PR dry run), how to re-run it for an existing tag,
and that the artifacts are unsigned.

#### Scenario: A maintainer reads the docs

- **WHEN** a maintainer reads the packaging section of `DEVELOPING.md`
- **THEN** they find the macOS artifact, the supported macOS version and
  architecture, the trigger paths, the re-run command for an existing tag, and
  the unsigned-build caveat

### Requirement: The application compiles on macOS

The application SHALL compile the C++ shell and the Rust static library with the
Apple Clang toolchain on the macOS runner, including the translation unit that
includes `<rhi/qrhi.h>`, and SHALL link without a system Little CMS library.

#### Scenario: The RHI translation unit compiles on macOS

- **WHEN** the macOS build configures and compiles the C++ shell
- **THEN** the translation unit that includes `<rhi/qrhi.h>` compiles and the
  build does not stop with a missing-header error

#### Scenario: A Qt built without Vulkan still compiles

- **WHEN** the C++ shell is configured against a Qt built without Vulkan (the
  official macOS Qt, which ships no `QVulkanInstance` header)
- **THEN** the interop translation unit compiles with its diagnostic probe
  stubbed out rather than failing on a missing Vulkan header

#### Scenario: The static library links on macOS

- **WHEN** the macOS build links the application
- **THEN** it does not require an external Little CMS library to be present on
  the runner

### Requirement: Qt private headers resolve through the exported target

The build SHALL obtain the Qt GUI private (RHI) include directories from Qt's
exported private target rather than a hand-built path, so the same configuration
resolves the headers on the Linux, macOS framework, and Windows Qt layouts.

#### Scenario: The private include directory is platform-correct

- **WHEN** CMake configures the project against a Qt installation that provides
  private headers
- **THEN** the private include directories come from the Qt-exported private
  target and the hand-built `${QT_INSTALL_HEADERS}/QtGui/<version>/QtGui` path is
  not used

#### Scenario: A missing private module fails configuration clearly

- **WHEN** CMake configures the project against a Qt installation without the
  GUI private module
- **THEN** configuration fails with an error naming the missing Qt private
  package rather than compiling a translation unit with an unresolved include

### Requirement: The macOS bundle runs its headless self-test

The deployed macOS bundle SHALL include the offscreen QPA plugin, so that
`pictura --headless` runs from the bundle alone without the build machine's Qt
install, and the release workflow's smoke check SHALL pass.

#### Scenario: The headless self-test passes from the bundle

- **WHEN** the deployed bundle is run as `pictura --headless --self-test` with
  the Qt plugin path unset
- **THEN** it finds the offscreen platform plugin inside the bundle, runs the
  self-test, and exits 0

#### Scenario: The GPU probe degrades where the platform has no backend

- **WHEN** the self-test runs on a platform whose wgpu build has no backend
  implemented for it (macOS, which the workspace builds Vulkan-only)
- **THEN** the GPU probe reports no GPU and the self-test continues on the CPU
  path rather than aborting the process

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
