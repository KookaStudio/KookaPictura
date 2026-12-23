# Design: package-manager-manifests

## Templates and generator

The templates are the manifests themselves with `@TOKEN@` placeholders (the
`Info.plist.in` style), because scoop's `$version` and the PKGBUILD's shell
variables make `$`-based templating unreadable. The tokens are `@VERSION@`,
`@SHA256_SETUP@`, `@SHA256_PORTABLE@`, `@SHA256_X86_64@`, and
`@SHA256_AARCH64@`.

`scripts/package-manifests.py generate --version <tag> --assets <dir> --out <dir>`
strips a leading `v`, requires a plain `X.Y.Z` version (an AUR `pkgver` cannot
hold `-`, and winget sorts prerelease suffixes differently from SemVer), hashes
the four assets it needs, renders every template in memory, refuses any output
that still holds a `@TOKEN@`, and only then writes:

```text
winget/manifests/k/KookaStudio/KookaPictura/X.Y.Z/KookaStudio.KookaPictura.yaml
winget/manifests/k/KookaStudio/KookaPictura/X.Y.Z/KookaStudio.KookaPictura.installer.yaml
winget/manifests/k/KookaStudio/KookaPictura/X.Y.Z/KookaStudio.KookaPictura.locale.en-US.yaml
scoop/kooka-pictura.json
aur/kooka-pictura-bin/PKGBUILD
aur/kooka-pictura-bin/.SRCINFO
```

The winget layout is the `winget-pkgs` repository path, so a maintainer copies
the folder into a fork unchanged.

## winget

The installer manifest describes the existing NSIS installer as it is:
`InstallerType: nullsoft` (winget supplies `/S` and `/D=`), `Scope: machine`
and `ElevationRequirement: elevatesSelf` because `installer.nsi` requests
`admin` and installs under `$PROGRAMFILES64`, `ProductCode: KookaPictura` and
`AppsAndFeaturesEntries` matching the uninstall key and its `DisplayName` and
`Publisher`, and `MinimumOSVersion: 10.0.17763.0` (Windows 10 1809, the floor
`DEVELOPING.md` states). The manifest schema is 1.6.0.

## scoop

The manifest points at the portable archive, whose root holds `bin\pictura.exe`
(`Compress-Archive stage\*`). It declares `bin`, a Start-menu shortcut,
`checkver` on the GitHub releases, and an `autoupdate` URL so a bucket's
`checkver` bot can bump it without this repository.

## AUR

`kooka-pictura-bin` has one source and one checksum per architecture. It
extracts the AppImage with `--appimage-extract` (no FUSE needed at install or
run time) and lays it out like `packaging/build-packages.sh` does for the
`.deb`/`.rpm`: the bundle under `/opt/kooka-pictura`, `/usr/bin/pictura` as a
symlink, and the desktop entry, icon, and metainfo under `/usr/share`. The
bundle's `appimage` package-method marker is removed. With no marker and no
`APPIMAGE` variable the updater classifies the install as a development build
and offers the release page, rather than offering to replace an AppImage that
does not exist. `ponytail:` a dedicated `aur`/package-manager method that tells
the user to update with their package manager is a follow-up if wanted.

`.SRCINFO` is rendered from its own template; the self-check sources the
rendered PKGBUILD in `bash` and compares its variables with the `.SRCINFO`
fields, so the two cannot drift.

## Release workflow

`package-manifests.yml` runs on `workflow_call` and `workflow_dispatch` only,
with its own concurrency group. It has no pull-request dry run: the generator's
self-check runs in the guards gate on every pull request, and the inputs are
release assets that a dry run would not have. It checks out the calling ref,
not the tag, so dispatching it for a tag cut before this change still finds the
script. `release-please.yml` calls it with `needs: [release-please, appimage,
windows]`. The bundle name ends in `-package-manifests.tar.gz`, which matches
none of the updater's asset suffixes.
