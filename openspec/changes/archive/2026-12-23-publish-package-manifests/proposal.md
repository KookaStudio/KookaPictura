# Proposal: publish-package-manifests

## Why

Every release attaches `KookaPictura-X.Y.Z-package-manifests.tar.gz`, but a
maintainer still has to open the winget PR, commit the scoop manifest, and push
the AUR package by hand (#1974). AUR users are also told they run a development
build, because the PKGBUILD can only remove the AppImage marker.

## What Changes

- `scripts/publish-manifests.py` publishes one channel from the generated
  manifests: a pull request to `microsoft/winget-pkgs` from the
  `KookaStudio/winget-pkgs` fork, a commit to `KookaStudio/scoop-bucket`, or a
  push to `aur.archlinux.org/kooka-pictura-bin.git`.
- A new `publish-manifests.yml` workflow runs it for the three channels
  independently. `release-please.yml` calls it after `package-manifests`, and it
  can be dispatched for an existing tag.
- A channel whose secret is not configured is skipped with a notice.
- The updater gains an AUR package method. The PKGBUILD writes an `aur` marker,
  and the update banner shows the AUR update command.

## Capabilities

### New Capabilities

- `meta/package-manager-publishing`: publishing the generated manifests to
  winget-pkgs, the scoop bucket, and the AUR.

### Modified Capabilities

- `meta/package-manager-manifests`: the PKGBUILD writes an `aur` marker instead
  of removing the AppImage one.
- `interop/app-updater`: detects AUR installs and shows their update command.

## Impact

- `scripts/publish-manifests.py`, `scripts/package-manifests.py`,
  `scripts/checks.toml`, `.github/workflows/publish-manifests.yml`,
  `.github/workflows/release-please.yml`,
  `packaging/package-managers/aur/PKGBUILD.in`,
  `crates/pictura-app/cpp/update_package.*`, `DEVELOPING.md`, `ROADMAP.md`.
- No new dependency: the script uses the Python standard library, `git`, and
  `ssh`.
- Maintainers must create the fork, the bucket repository, the AUR account, and
  the three secrets before a channel publishes.
