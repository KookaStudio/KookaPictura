## Why

The macOS workflow builds and checks an Intel DMG but publishes only the Apple
Silicon one, so Intel Mac users have nothing to download (#705).

## What Changes

- The release upload attaches `KookaPictura-<version>-macOS-x86_64.dmg` beside
  the Apple Silicon DMG. An Intel failure still does not block the latter.
- The in-app updater selects the DMG that matches its architecture. It selected
  `-macOS.dmg` on every Mac, which would hand an Intel install the arm64 build.

## Capabilities

### Modified Capabilities

- `meta/macos-release-build`: both DMGs are release assets.
- `interop/app-updater`: the macOS asset depends on the architecture.

## Impact

`.github/workflows/macos.yml`, `update_package.cpp`, `tst_app_updater.cpp`,
`DEVELOPING.md` and `README.md`. The download page on the website still offers
only the Apple Silicon DMG.
