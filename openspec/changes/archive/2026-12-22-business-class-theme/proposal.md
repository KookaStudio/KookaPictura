# Proposal

## Why

Issue #1951 requests additional UI themes beyond Dark, Light, Midnight, and
Sand. The Business Class reference is a dark, corporate charcoal interface with
yellow/gold borders separating the menu bar, tools column, workspace, panel
groups, options bar, and status bar.

## What Changes

- **Business Class theme family.** Add a fifth `ThemeFamily` value with an
  explicit dark-direction base ramp: charcoal workspace (`#1f2125`), chrome and
  panel surfaces (`#2e3034`), menu bar (`#2d2f33`), header/recessed strips
  (`#252728`), layers/list field (`#282a2e`), light text and icons, slate
  selection (`#4e4f53`), and a selected layer row matching the reference.
- **Yellow section borders.** Business Class uses gold/yellow border tokens:
  primary `border` and `border-header` (`#bdac50`), muted `border-subtle`
  (`#7a7242`), and the options-bar bottom edge (`#bdac50`). The menu bar and
  status bar gain top rules using the existing border tokens so the sections
  read as separated bands.
- **Selector, persistence, and chrome.** Edit > Preferences > General > Theme
  lists Business Class after Sand; selecting it applies live, persists
  `themeFamily = 4`, and restores at startup. The design-system browser and
  `--dump-theme` include Business Class. It follows the dark direction and
  reuses the dark-family light select chevron and sun theme-toggle icon.
- **Existing families unchanged.** Dark, Light, Midnight, and Sand default-level
  values and behaviour remain unchanged.

## Capabilities

### Modified Capabilities

- `ui/design-system`: adds the Business Class theme family, its charcoal and
  yellow-border palette, selector/persistence, brightness levels, browser
  entry, and dump coverage.

## Impact

- `crates/pictura-app/cpp/theme.{h,cpp}` — Business Class ramp, explicit
  `border-header` ramp field, menu/status border rules, family name/index
  helpers.
- `crates/pictura-app/cpp/frame*.cpp`, `preferences_dialog.cpp`,
  `design_system_dialog.cpp`, `design_system_dialog_pages.cpp`, `main.cpp` —
  Business Class selector/dump/browser entries and generalized layer-row
  selection token use.
- `crates/pictura-app/src/prefs/schema.rs` — normalize `themeFamily` to 0..4.
- `design-system.html` — regenerated from the token dump.
- Tests: `tst_design_system`, `tst_design_system_dialog`, `tst_preferences_ui`,
  `tst_theme_apply`, `tst_icon_assets`, `tst_clone_source_overlay`, and the
  Rust preferences tests.
- No new dependency or engine-crate change.
