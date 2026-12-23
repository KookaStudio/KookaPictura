# meta/package-manager-manifests Specification

## Purpose
Defines the winget, scoop, and AUR manifests generated from a release's
Windows installer, portable archive, and AppImages, and the release workflow
that attaches them to every release.

## Requirements

### Requirement: Package-manager manifests are generated from the release assets

`scripts/package-manifests.py generate` SHALL render the templates under
`packaging/package-managers/` for one release version and the directory holding
that release's assets. It SHALL accept the version with or without a leading
`v`, SHALL hash each asset it names with SHA-256, and SHALL write the winget
manifests in the `winget-pkgs` layout, the scoop manifest, and the AUR
`kooka-pictura-bin` PKGBUILD and `.SRCINFO`. No generated file SHALL keep an
unreplaced `@TOKEN@` placeholder.

#### Scenario: The winget manifests describe the NSIS installer [pmm_winget]

- **WHEN** the generator runs for `v0.5.0` with the four release assets present
- **THEN** it writes the version, installer, and `en-US` default-locale
  manifests for `KookaStudio.KookaPictura` under
  `winget/manifests/k/KookaStudio/KookaPictura/0.5.0/`, the installer manifest
  has `InstallerType: nullsoft`, `Scope: machine`, `ProductCode: KookaPictura`,
  one `x64` installer whose URL is the release's
  `KookaPictura-0.5.0-windows-x64-setup.exe` and whose `InstallerSha256` is that
  file's SHA-256, and every manifest carries `PackageVersion: 0.5.0` and
  `ManifestVersion: 1.6.0`

#### Scenario: The scoop manifest installs the portable archive [pmm_scoop]

- **WHEN** the generator runs for `0.5.0`
- **THEN** `scoop/kooka-pictura.json` parses as JSON with version `0.5.0`, a
  64-bit URL for `KookaPictura-0.5.0-windows-x64-portable.zip` and that file's
  SHA-256, `bin\pictura.exe` as its binary and shortcut, and `checkver` and
  `autoupdate` entries that need no change for the next release

#### Scenario: The AUR package installs either AppImage like the deb [pmm_aur]

- **WHEN** the generator runs for `0.5.0` and the PKGBUILD is sourced in `bash`
- **THEN** it names `kooka-pictura-bin` version `0.5.0`, has an x86_64 and an
  aarch64 source with each AppImage's SHA-256, its `package()` installs the
  extracted bundle under `/opt/kooka-pictura` with `/usr/bin/pictura` as a
  symlink and removes the bundle's package-method marker, and the `.SRCINFO`
  fields, including the host-library `depends`, equal the PKGBUILD's

#### Scenario: The AUR package installs files any user can run [pmm_aur_modes]

- **WHEN** the PKGBUILD's `package()` runs over an extracted AppImage whose
  directories are `0700` and some of whose files are world-writable
- **THEN** every installed directory is `0755`, no installed file is writable
  by group or others, every file is readable by all, and executables keep their
  execute bits

#### Scenario: Bad input writes nothing [pmm_refused]

- **WHEN** an asset is missing, or the version is empty, a prerelease such as
  `0.6.0-rc.1`, or not `X.Y.Z`
- **THEN** generation fails, names the problem, and writes no file

### Requirement: Every release carries its package-manager manifests

`.github/workflows/package-manifests.yml` SHALL run on `workflow_call` and
`workflow_dispatch` with a tag input, under a concurrency group of its own. It
SHALL download the release's Windows installer, portable archive, and both
AppImages, generate the manifests, and upload them as
`KookaPictura-X.Y.Z-package-manifests.tar.gz` to that release.
`release-please.yml` SHALL call it after the `appimage` and `windows` jobs. The
bundle's name SHALL match none of the updater's release-asset suffixes.

#### Scenario: The release workflow attaches the manifests [pmm_release_wiring]

- **WHEN** `release-please.yml` cuts a release
- **THEN** it calls `package-manifests.yml` with the tag after `appimage` and
  `windows`, and that workflow downloads the four assets, runs the generator,
  and uploads the `-package-manifests.tar.gz` bundle with `--clobber`

#### Scenario: The updater never selects the bundle [pmm_updater_ignores]

- **WHEN** the updater looks for an AppImage, deb, rpm, Windows, or macOS asset
  in a release that also holds the manifest bundle
- **THEN** the bundle's name ends with none of the suffixes the updater matches
