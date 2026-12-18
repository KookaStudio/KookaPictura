# Proposal

## Why

Issue #694: the Layer Style dialog lacks the effect-list control bar and the
effect default buttons Photoshop shows. #693 already shipped the add / move /
remove commands as text buttons and a visibility menu, and the dialog already
has Preview and `New Style…`. What is left is the fx menu's list commands,
`Make Default` / `Reset to Default`, and the icon bar itself. This is a
Photoshop CC-era extension beyond the CS6 parity target, built by owner
decision.

## What Changes

- The footer under the effect list becomes an icon bar: an `fx` menu button,
  then `+` (add an instance), up and down arrows (move within the effect's own
  type) and a trash button, each with a tooltip.
- The `fx` menu keeps the Show Effects master toggle and the per-row toggles,
  then adds `Show All Effects`, `Delete Hidden Effects` and `Reset to Default
  List`.
- Each effect page gets `Make Default` and `Reset to Default`. Make Default
  stores the page's settings as the user default for that effect type, kept
  across sessions; Reset to Default loads that default, or CS6's factory
  default when none is stored.

## Capabilities

### Modified Capabilities

- `ui/layer-style-dialog`: control bar list commands and effect defaults.

## Impact

Engine: a list-command function and field-default lookups in
`pictura-render` (`layer_style_list.rs`). Bridge: three functions in
`cxxqt_object/layer_style`. Shell: `layer_style_dialog.{h,cpp}` (new
`layer_style_dialog_bar.cpp` for the bar and the defaults). Tests: Rust unit
tests and a new `tst_layer_style_bar` Qt suite.
