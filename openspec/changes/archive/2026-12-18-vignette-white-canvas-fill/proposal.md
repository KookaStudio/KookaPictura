## Why

The default `Vignette (selection)` action filled its white layer only inside the
active selection, leaving the rest of the canvas transparent. Photoshop's
default action produces a white backdrop across the whole canvas behind the
feathered cutout.

## What Changes

- Fill the Vignette action's white layer across the full canvas, ignoring the
  active selection, while keeping the action's seven visible steps unchanged.
- Add a whole-layer fill path (`edit.fill` with `wholeLayer: true`) backed by a
  Rust fill bridge that uses the canvas bounds and no selection coverage.
- Keep the internal `wholeLayer` parameter out of the action tree's parameter
  rows so the panel still shows Using/Opacity/Mode.
- Update the Qt replay test to assert white pixels outside the selection.

## Capabilities

### Modified Capabilities

- `document/action-engine`: the default Vignette action fills the whole new
  layer with white.

## Impact

`crates/pictura-app` (fill bridge, `edit.fill` executor, tree parameter filter,
Qt test) and `crates/pictura-script` (Vignette step parameter, Rust test). No
document format, dependency, or documentation changes.
