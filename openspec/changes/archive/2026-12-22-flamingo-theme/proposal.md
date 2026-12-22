# Proposal

## Why

Issue #1951 requests additional UI themes beyond Dark, Light, Midnight, Sand,
and Business Class. Flamingo is the light-gray theme with purple, pink, and
lavender accents shown in the issue's reference screenshot. It keeps the chrome
calm and pleasant to look at while reserving lavender borders for the major
sections and leaving tabs and input fields borderless.

## What Changes

- **Flamingo theme family.** Add a sixth `ThemeFamily` value with an explicit
  light-direction base ramp: light-gray chrome (`#e4e4e4`) and workspace
  (`#d9d9d9`), lavender-gray header and panel strips (`#dcd9e1`), lavender menu
  bar (`#d9d2e1`), soft-lavender selected rows and color footer (`#d8cedf`),
  purple selection (`#8e5fae`), pink accent (`#d96aa0`), and dark charcoal text.
- **Borderless tabs and fields.** Add per-family tab and input border-width
  metrics. Flamingo sets both to zero so document tabs, panel tabs, numeric
  fields, text fields, combo/select fields, the workspace switcher, and the
  layers filter fields have no border; focus still shows a purple selection
  ring.
- **Lavender section borders.** Flamingo uses lavender for `border`,
  `border-header`, `border-subtle`, `border-column`, and `border-options-bar`
  so the workspace frame, menu and status bars, options bar, panel columns, and
  panel-group frames read as lavender-separated sections.
- **Selector, persistence, and chrome.** Edit > Preferences > General > Theme
  lists Flamingo after Business Class; selecting it applies live, persists
  `themeFamily = 5`, and restores at startup. The design-system browser and
  `--dump-theme` include Flamingo. It follows the light direction, uses the
  light-family dark select chevron, and shows the moon theme-toggle icon.
- **Existing families unchanged.** Dark, Light, Midnight, Sand, and Business
  Class default-level values, border widths, and behaviour remain unchanged.

## Capabilities

### Modified Capabilities

- `ui/design-system`: adds the Flamingo theme family, its light-gray and
  purple/pink/lavender palette, borderless tab and field metrics, lavender
  section borders, selector/persistence, brightness levels, browser entry, and
  dump coverage.

## Impact

- `crates/pictura-app/cpp/theme.{h,cpp}`, `theme_ramps.h` — Flamingo ramp,
  border-width metrics, stylesheet token wiring, family helpers.
- `crates/pictura-app/cpp/frame.h`, `preferences_dialog.cpp`,
  `design_system_dialog.cpp`, `design_system_dialog_pages.cpp`, `main.cpp` —
  Flamingo selector/dump/browser entries and documentation.
- `crates/pictura-app/src/prefs/schema.rs` — normalize `themeFamily` to 0..=5.
- `design-system.html` — regenerated from the token dump.
- Tests: `tst_design_system`, `tst_design_system_dialog`, `tst_preferences_ui`,
  `tst_theme_apply`, `tst_icon_assets`, `tst_clone_source_overlay`, and the
  Rust preferences tests.
- No new dependency or engine-crate change.
