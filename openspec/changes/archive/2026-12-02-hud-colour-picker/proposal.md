# Proposal

## Why

Painting tools have a modal colour dialog and a temporary Eyedropper. A
canvas HUD lets the user adjust hue and shade in the context of the image
with one press, drag, and release.

## What Changes

- Open a canvas colour picker from the painting gesture, and keep it open
  after the invocation modifiers are released.
- Offer a persistent Hue Strip or Hue Wheel preference in General.
- Allow a temporary Space axis lock and Alt/Option image sampling during
  the gesture. Commit only the foreground on release.
- Draw the HUD using Qt raster painting on supported window-system and
  compositor backends.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `ui/color-picker` gains the canvas HUD and its preference.

## Impact

Canvas input routing, the existing foreground and Eyedropper paths, and
the typed preferences store.
