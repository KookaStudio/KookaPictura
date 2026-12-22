# Proposal

## Why

The Business Class theme initially painted every structural outline with a
yellow/gold token. The follow-up design review marks specific elements that
should not carry yellow borders: the tools column and panel-column dividers,
the panel-group tabs, and disabled input controls (the Move options Group
combo, the Layers blend-mode combo, and the disabled Opacity/Fill fields).

## What Changes

- **Neutral column borders.** Add a `border-column` token, defaulting to
  `border-subtle` for Dark, Light, Midnight, and Sand, and set to neutral
  charcoal `#3f4247` for Business Class. The panel column and tools column use
  it instead of `border-subtle`.
- **Neutral panel-tab borders.** Add a `border-tab` token, defaulting to
  `border` for the existing families, and set to neutral charcoal `#3f4247`
  for Business Class. `QTabBar#panelTabBar::tab` uses it instead of `border`.
- **Neutral disabled-control borders.** Add a `border-disabled` token,
  defaulting to `border` for the existing families, and set to neutral gray
  `#4a4d52` for Business Class. Disabled input, button, checkbox, radio, and
  progress-bar rules use it instead of `border`.
- **Keep the main section accents.** Business Class keeps its yellow/gold
  `border`, `border-header`, `border-subtle`, and `border-options-bar` tokens
  for the panel-group frames, workspace frame line, options-bar edge, menu-bar
  and status-bar rules, and other section separators.
- **Existing families unchanged.** All new tokens fall back to the previous
  values for Dark, Light, Midnight, and Sand, so their stylesheets resolve
  identically.

## Capabilities

### Modified Capabilities

- `ui/design-system`: refines the Business Class theme family so column
  borders, panel-tab borders, and disabled-control borders are neutral rather
  than yellow.

## Impact

- `crates/pictura-app/cpp/theme.cpp` — new ramp fields/tokens and stylesheet
  token references.
- `crates/pictura-app/cpp/design_system_dialog_pages.cpp` — palette story lists
  the new border tokens.
- Tests: `tst_design_system` and `tst_theme_apply`.
- No new dependency, preference change, or engine-crate change.
