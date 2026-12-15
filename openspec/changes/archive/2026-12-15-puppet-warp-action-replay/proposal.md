## Why

#1811 shipped Puppet Warp for native-depth rasters, vector masks, and Smart
Objects but left Action replay deferred (#1792). An action recorded around
Edit > Puppet Warp captures nothing, so playback only opens an empty session
and batch runs cannot reproduce a deformation.

## What Changes

- Applying a Puppet Warp session while an action records appends one
  `edit.puppet.warp` step carrying a versioned, app-native parameter set:
  Mode, Density, Expansion, and each pin's rest point, target point, manual
  angle, and ordinal in depth order.
- Pin points are stored as fractions of the target's bounds, so the step
  replays on targets of other sizes. Expansion stays in pixels.
- Playback with the step's modal control off applies the recorded mesh to the
  current target without UI, as one undoable edit.
- Playback with the modal control on opens the Puppet Warp workspace seeded
  with the recorded pins and options; Apply continues playback with the
  confirmed values, Cancel stops it.
- A step that cannot apply (no eligible target, a malformed or newer payload,
  pins that do not fit the target mesh, or an identity result) fails with a
  named reason and changes nothing.
- The encoding is a Kooka extension, not an Adobe-interoperable descriptor:
  no CS6 oracle for Photoshop's Puppet Warp event exists.

## Capabilities

### Modified Capabilities

- `tools/puppet-warp`: record and replay a Puppet Warp step in Actions.

## Impact

`crates/pictura-app` (Rust parameter encode/decode and headless replay,
the editor seed, the command context handler and executor, a refusal-reason
channel on the command registry, and Qt tests). `ROADMAP.md` and `PARITY.md`
tick Action replay.
