## Why

Creating a History snapshot from the History panel was not recorded into a
custom action, and Blur (plus the other retouch/toning tools) was not recorded
because native tool strokes were refused before reaching the recorder. Users
could not replay either operation.

## What Changes

- Record History panel snapshot creation as `panel.history.newSnapshot` with the
  confirmed label, and replay that label.
- Capture retouch/toning strokes (Blur, Sharpen, Smudge, Dodge, Burn, Sponge)
  with their shared brush settings and tool-specific options.
- Add replay for those native stroke families through the same stroke engine,
  using the recorded options and samples.
- Keep mask and other unsupported native strokes refused with a named
  diagnostic.

## Capabilities

### Modified Capabilities

- `document/action-engine`: History snapshot creation and retouch/toning tool
  strokes record and replay.
- `ui/history-panel`: capturing a snapshot records an action step while Actions
  recording is active.

## Impact

`crates/pictura-app` (History panel registry wiring, tool-stroke payload and
replay, Rust tests, Qt regression test), `crates/pictura-script` (tool-stroke
replay-kind validation), and the action-engine/history-panel specs. No document
format or dependency change.
