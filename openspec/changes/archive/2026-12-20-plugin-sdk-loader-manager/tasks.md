# Tasks

## 1. Tests

- [x] 1.1 Write the `pictura-plugin` integration tests and the fixture plugin build.
- [x] 1.2 Write `tst_plugin_sdk` Qt tests for the manager, preferences, About dialog, error banner, menus and format filters.
- [x] 1.3 Add preference round-trip coverage for the two plug-in preferences.

## 2. Engine

- [x] 2.1 Add `crates/pictura-plugin` with `abi`, `kind`, `metadata`, `discovery`, `loader`, `host_api`, `sandbox`, `dispatch`, `registry` and `manager`.
- [x] 2.2 Implement discovery (`~` suppression, additional folder, Adobe report, duplicate ids), ABI validation, capability negotiation, pinned loading, panic disabling and menu models.
- [x] 2.3 Implement the host API pixel/undo/log/buffer contract and selector dispatch state machine.

## 3. App integration

- [x] 3.1 Add the Rust plugin bridge service and expose verbs through the existing runtime bridge.
- [x] 3.2 Add `AdditionalPluginsFolder` and `DisabledPluginIds` preferences in the Rust and C++ stores.
- [x] 3.3 Add `PluginHost`, `PluginListModel`, `PluginManagerDialog`, `PluginsPreferencesPage`, `AboutPluginDialog`, `PluginErrorBanner`, dynamic Filter/Import/Export menu population and format filters in Open/Save.
- [x] 3.4 Wire the Plug-ins preference command, About Plug-in command, menu reload and error banner.

## 4. Integration

- [x] 4.1 Update PARITY.md, ROADMAP.md and docs/dev/doc-code-parity-gaps.md.
- [x] 4.2 Build, run tests and gates, validate OpenSpec, archive the change.
