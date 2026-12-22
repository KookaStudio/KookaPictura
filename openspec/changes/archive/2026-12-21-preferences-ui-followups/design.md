# Design

## Brightness

`PreferencesDialog` uses a `QSpinBox` named `preferencesBrightness` with range
0..`Theme::kLevelCount - 1`, fixed size policy, and its standard up/down arrows,
placed directly in the General form row so it shares the field column's left
edge with the other controls. Its `valueChanged` emits
`brightnessLevelChanged`; `setBrightnessLevel` blocks signals while syncing.
The slider and `NumericField` are removed from the General page.

## Preferences menu

`CommandRegistry::buildMenuBar` sets `QAction::NoRole` on every created menu's
`menuAction()`. Qt's macOS text heuristic otherwise detects the title
"Preferences" and relocates the submenu to the application menu, taking Edit >
Preferences out of the Edit menu.

## Type engine choices

The East Asian and Middle Eastern and South Asian radio buttons are created
with `setAutoExclusive(false)`. Each toggled signal updates only its own
preference and emits its own change signal, so either or both may be selected
or cleared. The menu Language Options commands keep the same independent
semantics.
