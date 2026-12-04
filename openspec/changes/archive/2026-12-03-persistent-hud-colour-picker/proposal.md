# Persistent canvas colour picker

## Why

The canvas HUD currently treats the shortcut press as the start of picking and closes when that button is released. The smoke follow-up for #601 calls for an opening gesture that leaves the colour unchanged and lets the user make repeated picks.

## What Changes

- Keep the HUD open after the shortcut is released. Pick with an ordinary left click or drag.
- Dismiss with a left click outside or a right click inside. A right click outside dismisses and reaches the normal brush preset menu.
- Add a small top-right switch between Hue Strip and Hue Wheel. Reuse General Preferences to remember the mode.

## Capabilities

### Modified Capabilities

- `ui/color-picker` changes canvas HUD mouse ownership, picking, dismissal, and mode selection.

## Impact

The #1718 HUD widget, Qt input routing, scene-safe foreground updates, colour picker documentation, and Qt Test cases change.
