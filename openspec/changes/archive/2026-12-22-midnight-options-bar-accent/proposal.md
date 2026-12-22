# Proposal

## Why

The Midnight theme currently paints the top tool-options banner (the options
bar) with the same panel blue as the rest of the chrome. The reference design
asks for the banner to be a slightly darker dark blue with a hot-pink bottom
edge, making the tool options read as a distinct band.

## What Changes

- **Options-bar tokens.** Add `surface-options-bar` and `border-options-bar`
  tokens to the theme ramp and token contract. Dark and Light keep their current
  options-bar colours (surface and border); Midnight uses a darker blue surface
  (`#142f4c`) and a hot-pink bottom edge (`#ff3d9a`).
- **Stylesheet.** `QToolBar#optionsBar` uses the new background and bottom-border
  tokens. The options bar brightness levels shift both tokens with the rest of
  the palette.
- **Design-system story.** The Options bar story lists and previews the new
  tokens.

## Capabilities

### Modified Capabilities

- `ui/design-system`: adds the Midnight options-bar surface and hot-pink edge
  requirement.

## Impact

- `crates/pictura-app/cpp/theme.cpp` — ramp fields, token values, stylesheet.
- `crates/pictura-app/cpp/design_system_dialog_pages.cpp` — Options bar story
  token list and description.
- Tests: `tst_design_system` and `tst_theme_apply`.
- No new dependency, no preference or engine change.
