# meta/appimage-update-metadata Specification

## Purpose
Defines the build-time AppImage desktop metadata, embedded GitHub Releases
update information, and published `.zsync` asset that let AppImage managers
identify releases and perform delta updates.

## Requirements

### Requirement: AppImage desktop entry carries build-time metadata

The AppImage build SHALL stage the desktop entry with `X-AppImage-Homepage`,
`X-AppImage-Name`, `X-AppImage-Version`, `X-AppImage-Arch`, and
`X-AppImage-UpdateURL`. `X-AppImage-Version` SHALL be generated from the build's
release or dry-run version without a leading `v` and SHALL NOT be hardcoded in
the committed desktop entry; `X-AppImage-Arch` SHALL match the architecture
being built. The staged metadata SHALL be present in both the AppDir root
desktop entry and `usr/share/applications/pictura.desktop`. Staging SHALL fail
for a missing `[Desktop Entry]` section or an empty or malformed version/arch.

#### Scenario: Desktop metadata is staged for both architectures [aim_desktop_metadata]

- **WHEN** `check-appimage-metadata.py stage` stages `packaging/pictura.desktop`
  for `x86_64` and `aarch64` with version `0.5.0`, and the AppImage job verifies
  both AppDir desktop entries
- **THEN** each entry has the five `X-AppImage-*` keys with the matching
  homepage, name, version, arch, and update URL, with no duplicate keys

#### Scenario: The desktop version is generated at build time [aim_version_build_time]

- **WHEN** the base desktop entry is staged with release version `0.5.0` and
  with dry-run version `0.0.0~pr1873`
- **THEN** the committed desktop entry has no `X-AppImage-Version`, and each
  staged entry carries the version passed to the build

#### Scenario: Invalid desktop metadata is refused [aim_invalid_metadata]

- **WHEN** staging is given no `[Desktop Entry]` section, an empty version, a
  version containing a newline, or an architecture containing whitespace
- **THEN** staging fails without writing metadata

### Requirement: The AppImage embeds GitHub Releases update information

The AppImage build SHALL embed
`gh-releases-zsync|KookaStudio|KookaPictura|latest|KookaPictura-*-<arch>.AppImage.zsync`
as update information, SHALL generate the matching `.AppImage.zsync` beside the
AppImage, and SHALL verify before smoke-testing that the `.zsync` header names
the AppImage and carries a SHA-1 and that the exact update-information string is
present in the AppImage.

#### Scenario: Update information names the architecture asset [aim_update_info]

- **WHEN** update information is generated for `x86_64` and `aarch64`
- **THEN** it is the `gh-releases-zsync` string with `KookaStudio`,
  `KookaPictura`, `latest`, and the architecture-specific
  `KookaPictura-*-<arch>.AppImage.zsync` filename; malformed owner or empty repo
  values are refused

#### Scenario: The zsync file and embedded update information are verified [aim_zsync_generated]

- **WHEN** the AppImage job packs the AppImage with `LDAI_UPDATE_INFORMATION`
  and `LDAI_VERSION` after installing `zsync`
- **THEN** the generated `.zsync` has `Filename`, `URL`, and `SHA-1` headers for
  that AppImage, and the AppImage contains the exact update-information string

### Requirement: The .zsync asset is published with each AppImage

The AppImage workflow SHALL keep `KookaPictura-<version>-<arch>.AppImage.zsync`
in the per-architecture workflow artifact beside the AppImage and SHALL upload
it to the GitHub Release beside the AppImage with `--clobber` on release and
manual re-runs. A Release-PR dry run SHALL keep both files as workflow artifacts
and upload nothing.

#### Scenario: The zsync asset ships beside the AppImage [aim_zsync_published]

- **WHEN** the AppImage workflow publishes a release, re-runs a tag, or
  dry-runs the Release PR
- **THEN** the per-architecture artifact and release upload patterns include
  `KookaPictura-*.AppImage.zsync` with the AppImage
