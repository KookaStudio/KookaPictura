# Proposal

## Why

Healing Brush controls need a compact workspace and a clear sampling gesture. Its tip controls currently update shared settings while most of those settings never reach a healing stroke.

## What Changes

- Wire brush geometry and supported tablet inputs into healing dabs.
- Present patterns in a resizable thumbnail chooser and open Clone Source through the existing dock or flyout.
- Add compact controls for angle, pressure override, and diffusion. Preserve Alt-click sampling through the canvas input route.

## Capabilities

### Modified Capabilities

- `tools/healing-brushes` adds brush tip, source chooser, and canvas sampling requirements.

## Impact

Healing Brush UI, Clone Source presentation, paint engine, and focused regression coverage.
