## Context

Puppet Warp is a non-blocking workspace session (`PuppetWarpEditor`) over a
Rust `PuppetWarpSession` that already splits into begin, configure, and commit.
Actions replay a command through `CommandRegistry::executeRecorded`: an
executor for non-modal playback, a context handler for modal playback. Liquify
is the precedent for an interactive editor that records its result as params.

## Decisions

- **App-native payload.** `edit.puppet.warp` stays an auto-classified
  app-native command (dialog mode Optional). Its params are a JSON object:
  `{"version":1,"mode":m,"density":d,"expansion":e,"pins":[[rx,ry,tx,ty,angle,ordinal],…]}`.
  `angle` is radians or `null` for Auto. The `.atn` writer already stores
  app-native params as one JSON item, so no codec change is needed.
- **Relative pins.** Rest and target points are divided by the target
  snapshot's width and height at record time and multiplied back at replay.
  Expansion is a pixel padding and is kept in pixels; Density is a mesh
  setting and is kept as its option index.
- **Encode/decode in Rust.** `puppet_warp/replay.rs` owns the encoding and its
  validation (version, field count, finite values, at most 32 pins, unique
  ordinals, ranges). The bridge exposes `puppet_warp_record` (session → JSON),
  `puppet_warp_seed` (JSON + session → packed absolute pins and options) and
  `puppet_warp_replay` (view + JSON → empty string or a named reason).
- **Recording.** `ToolController::commitPuppetWarp` emits
  `puppetWarpCommitted(params)` after a successful commit; the transform menu
  wiring forwards it to `recordCommand`. A refused commit records nothing.
- **Headless playback.** The executor calls `puppet_warp_replay`, which begins
  a session on the current target, configures the decoded mesh, and commits.
  The same stale-target, bounds, and identity refusals as interactive Apply
  apply.
- **Modal playback.** The context handler for `CommandMode::Modal` begins the
  workspace, seeds it from the params, and runs a local `QEventLoop` until the
  session ends. Apply writes the confirmed params to `outParams` and sets
  `applied`; Cancel or teardown leaves it false, which stops playback.
- **Named refusal.** `CommandRegistry` gains `refuseReplay(reason)`, which an
  executor calls before returning false; `lastError()` then reads
  `command <id> refused replay: <reason>`.

## Risks and trade-offs

The nested event loop in modal playback lets the user switch documents; the
existing binding refresh cancels the session, which ends the loop as a cancel.
Relative pins on a target with a different aspect ratio stretch the pin layout
with it; that is the documented trade for size independence. Mesh topology
depends on the target's alpha, so a recorded rest point can miss the mesh of a
different target; the step then refuses rather than dropping pins.
