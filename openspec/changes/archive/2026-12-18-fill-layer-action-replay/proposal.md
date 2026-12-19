## Why

Recording `Layer > New Fill Layer > Solid Color…` produced a
`layer.new.fill.solidColor` step with no parameters and no replay executor, so
playing the action failed with "no executor for command
layer.new.fill.solidColor". The same gap covered the Gradient and Pattern fill
layer commands.

## What Changes

- Record the confirmed fill layer creation options (kind, content payload, name,
  color label, blend mode, opacity, clipping) for Solid Color, Gradient, and
  Pattern fill layers.
- Add replay executors for `layer.new.fill.solidColor`,
  `layer.new.fill.gradient`, and `layer.new.fill.layer.pattern` that create the
  fill layer through `add_fill_layer`.
- Keep an older empty-parameter fill step playable: Solid Color falls back to the
  current foreground color, Gradient to the default gradient, and Pattern to the
  first available pattern.

## Capabilities

### Modified Capabilities

- `document/action-engine`: fill layer creation commands record their confirmed
  options and replay through the fill-layer bridge.

## Impact

`crates/pictura-app` (fill layer editor result, menu registrar handlers and
executors, Qt regression test) and the action-engine spec. No document format,
dependency, or `.atn` container change.
