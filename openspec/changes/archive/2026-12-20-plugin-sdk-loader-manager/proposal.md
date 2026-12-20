## Why

`docs/09-automation/plugin-sdk.md` (`AUTO-012`) and
`docs/01-architecture/plugin-and-scripting-abi.md` (`ARCH-011`) specify a
Rust-native C-ABI plug-in model, discovery and the Plug-in manager surface, but
no `pictura-plugin` crate, loader, metadata model or manager dialog exists and
`Edit > Preferences > Plug-ins` is a disabled placeholder (parity gaps AUTO-8
and P-PREF-09, #623).

## What Changes

- Add the Qt-free `pictura-plugin` crate: `abi`, `kind`, `metadata`,
  `discovery`, `loader`, `host_api`, `dispatch`, `manager`, `registry` and
  `sandbox` modules.
- Discover plug-ins from the Plug-ins folder and the Additional Plug-ins
  Folder, suppress entries named with a leading `~`, skip non-plug-in binaries
  silently, report Adobe binaries as unsupported, and let the first duplicate
  id win.
- Load dynamic libraries through the single versioned entry symbol, validate
  the ABI header, negotiate capabilities, catch panics as `OP_ERR_PANIC` and
  disable the failing plug-in, and never unload the library.
- Expose plug-in kinds and menu models for Filter (including the `Other`
  overflow), Import, Export and Open/Save format lists.
- Add the `PluginsPreferencesPage` (Additional Plug-ins Folder, reload, `~`
  note), `PluginManagerDialog` and `PluginListModel`, `AboutPluginDialog` and
  `PluginErrorBanner`, wired into the existing Plug-ins preference command and
  Help > About Plug-in command.
- Persist `AdditionalPluginsFolder` and `DisabledPluginIds` preferences, and
  route the Plug-ins preference command and About Plug-in command.
- Update `PARITY.md`, `ROADMAP.md` and the parity-gap register.

## Capabilities

### New Capabilities

- `interop/plugin-sdk`: C-ABI plug-in loading, discovery, capability
  negotiation, dispatch, menu routing, manager and About surfaces.

## Impact

New `crates/pictura-plugin` workspace crate (using the existing `libloading`
and `pictura-error` dependencies; no new third-party dependency), app Rust
bridge, Qt preferences/dialog/menu files, tests, and trackers. No PSD changes
and no Adobe binary compatibility.
