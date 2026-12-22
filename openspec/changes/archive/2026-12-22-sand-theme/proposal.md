# Proposal

## Why

Issue #1951 requests additional UI themes beyond Dark, Light, and Midnight. The
next requested theme is Sand, a warm beige/cream theme shown in the reference
screenshot, with an orange bottom edge on the top tool-options banner.

## What Changes

- **Sand theme family.** Add a fourth `ThemeFamily` value with its own explicit
  light-direction base ramp: cream chrome/panels (`#f1e3d3`), tan menu bar
  (`#ce9b78`), beige tab/header strips (`#e2cfb7`), warm workspace
  (`#decfbb`), middle panel (`#decdb5`), color-panel footer (`#d4bb9f`),
  layers field (`#d6c2a7`), selected layer row (`#e1c7ae`), dark-brown text
  and icons, and warm selection/accent colours.
- **Options bar accent.** Sand uses the existing `surface-options-bar` and
  `border-options-bar` tokens with the chrome cream (`#f1e3d3`) and orange
  bottom edge (`#ffa348`).
- **Menu bar surface.** Add a `surface-menu-bar` token so Sand can paint the
  menu bar tan while Dark, Light, and Midnight keep their existing menu-bar
  surface.
- **Selector, persistence, and chrome.** Edit > Preferences > General > Theme
  lists Sand after Midnight; selecting it applies live, persists
  `themeFamily = 3`, and restores at startup. The menu-bar theme button shows
  the moon for Sand (light direction), and the design-system browser and
  `--dump-theme` include Sand.

## Capabilities

### Modified Capabilities

- `ui/design-system`: adds the Sand theme family and its palette, options-bar
  accent, selector/persistence, brightness levels, browser entry, and dump
  coverage.

## Impact

- `crates/pictura-app/cpp/theme.{h,cpp}` — Sand ramp, `surface-menu-bar` token,
  light-direction checks for Sand, family name/index helpers.
- `crates/pictura-app/cpp/frame_chrome.cpp`, `preferences_dialog.cpp`,
  `design_system_dialog.cpp`, `main.cpp` — Sand selector/dump entries and
  light-family toggle icon.
- `crates/pictura-app/src/prefs/schema.rs` — normalize `themeFamily` to 0..3.
- `design-system.html` — regenerated from the token dump.
- Tests: `tst_design_system`, `tst_design_system_dialog`, `tst_preferences_ui`,
  `tst_theme_apply`, `tst_icon_assets`, `tst_clone_source_overlay`, and the
  Rust preferences tests.
- No new dependency or engine-crate change.
