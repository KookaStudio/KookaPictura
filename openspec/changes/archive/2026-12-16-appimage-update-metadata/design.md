# Design: appimage-update-metadata

## Desktop metadata

`packaging/pictura.desktop` stays the shared base entry installed by CMake, so
`.deb`/`.rpm` do not grow AppImage-only keys. Before linuxdeploy packs the
AppImage, the workflow calls:

```text
check-appimage-metadata.py stage \
  --source packaging/pictura.desktop \
  --dest AppDir/usr/share/applications/pictura.desktop \
  --version "${VERSION#v}" --arch "${{ matrix.arch }}" --homepage "$HOMEPAGE"
```

The script updates or inserts the five `X-AppImage-*` keys in `[Desktop Entry]`
and keeps the rest of the file intact. `VERSION` is the existing workflow
expression: the release tag without its leading `v`, or `0.0.0~pr<N>` on a
Release-PR dry run. `linuxdeploy` symlinks the root desktop entry to this file,
so both copies carry the keys; `appimagetool` also sees the same `LDAI_VERSION`
and writes the same `X-AppImage-Version` to the root entry.

`X-AppImage-Homepage` and `X-AppImage-UpdateURL` both use the repository
homepage URL, matching the issue's requested desktop fields; the actual update
channel is carried by the embedded update information.

## Update information and .zsync

`appimagetool -u` generates the `.zsync` beside the AppImage only when
`zsyncmake` is installed, so the pack job installs the `zsync` package.
`linuxdeploy-plugin-appimage` passes `LDAI_UPDATE_INFORMATION` to
`appimagetool -u` and `LDAI_VERSION` as `$VERSION`. The update information is:

```text
gh-releases-zsync|KookaStudio|KookaPictura|latest|KookaPictura-*-<arch>.AppImage.zsync
```

The wildcard matches the versioned asset for the same architecture while the
release tag `latest` follows stable releases. `zsyncmake` writes the AppImage
basename as `Filename:` and `URL:`, which is relative to the `.zsync` asset's
GitHub Release download URL.

The pack step verifies both desktop entries, checks the `.zsync` header names
the AppImage and carries a SHA-1, and greps the AppImage for the exact update
information string before smoke-testing. The artifact upload and release upload
both include the `.AppImage.zsync` next to the `.AppImage`.

## Checks

`scripts/check-appimage-metadata.py --self-check` covers staging, idempotency,
build-time version generation, invalid inputs, update-information patterns,
`.zsync` header verification, and the workflow wiring. Its default mode stages
the real desktop entry for both architectures against `version.txt` and checks
the workflow wiring. `scripts/checks.toml` runs both forms in the guards gate.
