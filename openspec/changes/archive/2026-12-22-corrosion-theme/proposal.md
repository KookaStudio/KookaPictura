# Proposal

## Why

Issue #1951 requests additional UI themes beyond Dark, Light, Midnight, Sand,
Business Class, and Flamingo. Corrosion is the rusted-metal theme shown in the
issue's reference screenshot (labelled Rusty there): dark earthy brown chrome,
toned-down taupe surfaces, and muted rust/copper accents.

## What Changes

- **Corrosion theme family.** Add a seventh `ThemeFamily` value with an explicit
  dark-direction base ramp: earthy brown workspace (`#423834`), taupe chrome and
  panel surfaces (`#7d7060`), dark-brown menu bar (`#453934`), brown
  header/recessed strips (`#65584e` / `#62564b`), warm taupe layers/list field
  (`#746759`), darker middle panel (`#7b7260`), color-panel footer (`#6e6255`),
  selected layer row (`#95887b`) with light selected-row text (`#f7f2ea`),
  muted rust selection (`#8a5a3c`), toned copper accent (`#c47b4a`) and link
  (`#d6a878`), and dark earthy borders.
- **Options-bar surface and edge.** Corrosion uses the existing
  `surface-options-bar` and `border-options-bar` tokens with a taupe options
  bar (`#7d705e`) and a dark-brown bottom edge (`#625649`).
- **Selector, persistence, and chrome.** Edit > Preferences > General > Theme
  lists Corrosion after Flamingo; selecting it applies live, persists
  `themeFamily = 6`, and restores at startup. The design-system browser and
  `--dump-theme` include Corrosion. It follows the dark direction, uses the
  dark-family light select chevron, and shows the sun theme-toggle icon.
- **Existing families unchanged.** Dark, Light, Midnight, Sand, Business
  Class, and Flamingo default-level values and border widths remain unchanged.

## Capabilities

### Modified Capabilities

- `ui/design-system`: adds the Corrosion theme family, its earthy brown and
  muted rust palette, options-bar surface/edge, selector/persistence,
  brightness levels, browser entry, and dump coverage.

## Impact

- `crates/pictura-app/cpp/theme.{h,cpp}`, `theme_ramps.h` — Corrosion ramp,
  stylesheet token wiring, family helpers.
- `crates/pictura-app/cpp/frame.h`, `preferences_dialog.cpp`,
  `design_system_dialog.cpp`, `design_system_dialog_pages.cpp`, `main.cpp` —
  Corrosion selector/dump/browser entries and documentation.
- `crates/pictura-app/src/prefs/schema.rs` — normalize `themeFamily` to 0..=6.
- Tests: `tst_design_system`, `tst_design_system_dialog`, `tst_preferences_ui`,
  `tst_theme_apply`, `tst_icon_assets`, `tst_clone_source_overlay`, and the
  Rust preferences tests.
- No new dependency or engine-crate change.
