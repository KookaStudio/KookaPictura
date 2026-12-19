## Why

Changing a layer's blend mode from the Layers panel was not recorded in a
custom action, and other Layers-panel property edits (opacity, fill, lock,
visibility, rename, color label, link) and adjustment-layer creation were not
replayable. Playing such an action skipped the property changes or failed with
no executor.

## What Changes

- Add app-native action commands for layer blend mode, opacity, fill, visibility,
  rename, color label, and lock, recorded from the Layers panel controls.
- Add replay executors for those commands, plus link/unlink, move up/down,
  arrange front/forward/back, and delete hidden layers.
- Record adjustment-layer creation from the Adjustments panel, Layers panel,
  and Layer > New Adjustment Layer menu, and add executors for those commands.
- Allow recorded non-modal commands without a dedicated executor to replay
  through their registered command handler.

## Capabilities

### Modified Capabilities

- `document/action-engine`: layer property edits and adjustment-layer creation
  record their values and replay on the active layer/document.

## Impact

`crates/pictura-app` (Layers panel recording, adjustment-layer creation result,
menu executors, command replay fallback, Qt tests), `crates/pictura-script`
(app-native command definitions), and the action-engine spec. No document
format, dependency, or `.atn` container change.
