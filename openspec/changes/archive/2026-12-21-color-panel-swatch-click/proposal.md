## Why

Clicking a Color panel foreground or background swatch currently opens the
Color Picker immediately, so a user cannot switch the active foreground or
background colour without a modal dialog. The swatch should select the active
colour on a single click, and only open the picker on a double-click.

## What Changes

- A single click on the Color panel's foreground or background swatch selects
  that swatch as the active colour without opening a dialog.
- A double-click on either swatch opens the Color Picker for that swatch.
- Update the Color panel tests and existing picker entry points to double-click
  the swatch.

## Capabilities

### Modified Capabilities

- `ui/color-swatches-panel`
