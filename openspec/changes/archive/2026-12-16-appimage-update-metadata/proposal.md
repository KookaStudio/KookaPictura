# Proposal: appimage-update-metadata

## Why

The AppImage carries no AppImage-manager metadata and no update information, so
managers such as AppManager cannot identify the version/homepage or discover
new releases, and AppImageUpdate has no `.zsync` asset to perform delta updates.
Issue #1873 asks for the desktop entry fields, embedded GitHub Releases update
information, and a published `.zsync` file beside each AppImage.

## What Changes

- The AppImage build stages `packaging/pictura.desktop` into the AppDir with
  `X-AppImage-Homepage`, `X-AppImage-Name`, `X-AppImage-Version`,
  `X-AppImage-Arch`, and `X-AppImage-UpdateURL`. The version is generated from
  the workflow's release/dry-run `VERSION` (without a leading `v`), and the arch
  matches the matrix leg; nothing is hardcoded in the committed desktop file.
- `appimage.yml` installs `zsync` (for `zsyncmake`), packs the AppImage with
  `LDAI_UPDATE_INFORMATION=gh-releases-zsync|KookaStudio|KookaPictura|latest|KookaPictura-*-<arch>.AppImage.zsync`
  and `LDAI_VERSION`, then verifies the staged desktop metadata, the generated
  `.zsync` header, and the update-information string embedded in the AppImage.
- The per-architecture workflow artifact and the GitHub Release upload include
  `KookaPictura-<version>-<arch>.AppImage.zsync` alongside the AppImage. The
  Release-PR dry run still keeps both as workflow artifacts and uploads nothing.
- `scripts/check-appimage-metadata.py` owns staging, update-information
  generation, and verification, with a self-check and a tree check added to
  `scripts/checks.toml`.

## Capabilities

### New Capabilities

- `meta/appimage-update-metadata`: build-time AppImage desktop metadata,
  embedded `gh-releases-zsync` update information, and published `.zsync`
  assets.

### Modified Capabilities

None.

## Impact

- `.github/workflows/appimage.yml`, `scripts/check-appimage-metadata.py`,
  `scripts/checks.toml`.
- No runtime application code, no new third-party actions, and no change to the
  `.deb`/`.rpm`/snap/Flatpak desktop entries.
