## Why

The `Cast Shadow (type)` default action replayed with a much sharper, darker
shadow than Photoshop's output. The engine's Gaussian Blur radius is its 3σ
support, while Photoshop's recorded Radius 2.8 is the Gaussian σ; passing 2.8
to the engine produced σ 0.93. The action still needs to show Photoshop's
`Radius: 2.8` row while replaying σ 2.8 for a matching soft shadow.

## What Changes

- Record the `Cast Shadow (type)` Gaussian Blur step's internal filter payload
  as radius 8.4 (engine σ 2.8) while keeping its `radius` display field 2.8.
- Assert the replay's soft shadow in the Cast Shadow Qt test.

## Capabilities

### Modified Capabilities

- `document/action-engine`: the default Cast Shadow action replays Gaussian
  Blur with Photoshop's Radius 2.8 softness while showing the 2.8 label.

## Impact

`crates/pictura-script` (default action payload and tests) and
`crates/pictura-app` (Cast Shadow replay test). No filter engine, UI, `.atn`
container, or dependency changes.
