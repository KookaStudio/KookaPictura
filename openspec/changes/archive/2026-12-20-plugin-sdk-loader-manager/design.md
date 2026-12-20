## Context

`ARCH-011` fixes the versioned C ABI (`kookapictura_plugin_entry_v1`, a
`#[repr(C)]` `OpPluginApi` header, capability bitset, host function table and
process request/result), and `AUTO-012` maps it onto CS6 plug-in kinds, menu
placement, discovery and user-visible dialogs. The application's Rust bridge is
compiled as a static library linked into the Qt shell; C++ calls plain
`#[cxx_qt::bridge]` free functions with JSON payloads, as the scripting and
preferences bridges already do.

## Decisions

- **New engine crate.** `pictura-plugin` stays Qt-free so the ABI, discovery,
  metadata, host API, dispatch state machine and manager are unit-testable
  headless. It depends on `pictura-error` for the shared status codes and on
  the already-locked `libloading` for `dlopen`/`LoadLibrary`.
- **Process-wide service in the app bridge.** A mutex-protected
  `PluginManager` lives in `crates/pictura-app/src/plugin_bridge.rs`; the
  existing `app_runtime_bridge` bridge exposes configure/snapshot/enable/about/
  dispatch/format-filter verbs. The window configures it from preferences at
  startup and on reload, so open/save filter helpers can read the cached
  format list without rescanning.
- **Pinned libraries.** `LoadedPlugin` keeps a `ManuallyDrop<Library>` and
  calls `shutdown` without `dlclose`; hot reload constructs a new manager and
  drains the old one.
- **Capability denial is a status, not a crash.** `HostCaps` defaults to every
  capability except network and filesystem; the host intersects wanted caps
  and every host callback re-checks its capability bit, returning
  `OP_ERR_CAPABILITY` on denial.
- **Panic handling.** Exported plug-in functions wrap their work in
  `catch_unwind` and return `OP_ERR_PANIC`; the host maps that status to a
  disabled plug-in with a recorded error and leaves its own state usable.
- **Test fixture.** `crates/pictura-plugin/build.rs` compiles a tiny Rust
  cdylib fixture from `tests/fixture_plugin.rs` for the platform's dynamic
  library suffix, parameterized by compile-time environment strings for each
  behaviour (filter, format, import, panic, long name, capability denial, ABI
  mismatch). No test references an Adobe binary literal; discovery recognises
  the extension by its `8b` prefix.
- **UI split.** C++ adds `PluginHost` (preferences wiring and menu population),
  `PluginListModel`/`PluginManagerDialog`, `PluginsPreferencesPage`,
  `AboutPluginDialog` and `PluginErrorBanner`, following the existing dialog
  and Qt Test patterns. Plug-in format labels are appended to the existing
  open/save filter lists.

## Risks / Trade-offs

- The ABI has no file-format extension field; a format plug-in's extension is
  derived from the final reverse-DNS id segment for the Open/Save type label.
  This is a documented approximation until a future ABI minor adds explicit
  format descriptors.
- Libraries are intentionally never unloaded, so repeated reloads in one
  process leak their mapping, as `ARCH-011` specifies.
- File-format round-trip dispatch is verified with an in-process plugin in the
  engine tests; the dynamic fixture covers the selector sequence and menu
  routing.

## Rollback

Remove `crates/pictura-plugin`, the app bridge verbs, the C++ plugin UI files,
the two preference fields, and revert the two catalogue commands and trackers.
No persisted PSD data or dependency graph change is involved.
