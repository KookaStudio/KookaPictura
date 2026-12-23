# Proposal: package-manager-manifests

## Why

A release ships raw assets only (AppImage, `.deb`/`.rpm`, snap, Flatpak, DMG,
Windows portable `.zip` and NSIS `setup.exe`). Issue #709 asks for
package-manager manifests so Windows and Arch users can install and update
through winget, scoop, and the AUR. Nothing generates them today, and writing
them by hand for each release means copying four SHA-256 sums.

## What Changes

- Templates for the winget multi-file manifest (`KookaStudio.KookaPictura`,
  `InstallerType: nullsoft`), the scoop manifest for the portable archive, and
  the AUR `kooka-pictura-bin` PKGBUILD and `.SRCINFO` for the x86_64 and
  aarch64 AppImages live under `packaging/package-managers/`.
- `scripts/package-manifests.py generate` fills the templates from a release
  version and the downloaded release assets, computing each asset's SHA-256,
  and refuses a missing asset or a version the package managers cannot carry.
- A new `package-manifests.yml` workflow, called by `release-please.yml` after
  the AppImage and Windows uploads and dispatchable for an existing tag,
  downloads those assets, generates the manifests, and attaches
  `KookaPictura-X.Y.Z-package-manifests.tar.gz` to the release.
- Publishing to `microsoft/winget-pkgs`, a scoop bucket, and the AUR stays a
  manual maintainer step (follow-up issue). The Homebrew cask waits for the
  signed and notarized macOS build (#704) and gets its own follow-up issue.

## Capabilities

### New Capabilities

- `meta/package-manager-manifests`: winget, scoop, and AUR manifests generated
  from the release assets and attached to every release.

### Modified Capabilities

None.

## Impact

- `packaging/package-managers/**`, `scripts/package-manifests.py`,
  `scripts/checks.toml`, `.github/workflows/package-manifests.yml`,
  `.github/workflows/release-please.yml`, `DEVELOPING.md`, `ROADMAP.md`.
- No application code and no new dependency: the generator uses the Python
  standard library, and the workflow uses the pinned `actions/checkout` and the
  runner's `gh`.
