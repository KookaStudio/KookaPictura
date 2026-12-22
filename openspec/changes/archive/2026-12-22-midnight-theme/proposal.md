# Proposal

## Why

Issue #1951 asks for additional UI themes beyond the existing dark and light
families. The first requested theme is Midnight, a deep-blue dark theme shown in
the issue's reference screenshot. It is available from Edit > Preferences >
General > Theme, alongside Dark and Light.

## What Changes

- **Midnight theme family.** Add a third `ThemeFamily` value with its own
  explicit base ramp sampled from the reference screenshot: deep navy workspace
  (`#0f2033`), blue chrome surfaces (`#173a61`), darker tab/header strips
  (`#142f4c`), layers/list surfaces (`#173355`), and blue selection
  (`#245892`), with light text and icons.
- **Selector, persistence, and chrome.** Edit > Preferences > General > Theme
  lists Dark, Light, and Midnight. Selecting Midnight applies it live and
  persists `themeFamily = 2`; startup restores it. The developer design-system
  browser and the `--dump-theme` family list include Midnight too.
- **Levels and existing families unchanged.** Midnight uses the same four
  brightness levels and shade direction as the dark family. Dark and Light
  default-level values, token keys, and the existing light/dark menu-bar toggle
  behaviour are unchanged.

## Capabilities

### Modified Capabilities

- `ui/design-system`: adds the Midnight theme family, its Preferences selector
  and persistence, its four brightness levels, design-system browser support,
  and its inclusion in the machine-readable theme dump.

## Impact

- `crates/pictura-app/cpp/theme.{h,cpp}` — Midnight ramp, family name/index
  helpers, family-aware palette/tokens/stylesheet.
- `crates/pictura-app/cpp/frame*.cpp`, `preferences_dialog.cpp`,
  `design_system_dialog.cpp`, `main.cpp` — family index mapping and selector /
  dump entries.
- `crates/pictura-app/src/prefs/schema.rs` — normalize `themeFamily` to 0..2.
- Tests: `tst_design_system`, `tst_preferences_ui`, `tst_theme_apply`,
  `tst_design_system_dialog`, and the Rust preferences tests.
- No new dependency, no engine-crate change.
