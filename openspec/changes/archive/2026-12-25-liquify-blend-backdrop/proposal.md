# Proposal

Tracking issue: #811.

## Why

Liquify's Show Backdrop offers a Blend mode that is drawn as a Difference: where
the backdrop and the layer agree the preview turns black. The mode does not do
what its name says.

## What Changes

- Blend multiplies the backdrop into the distorted layer at the backdrop's
  Opacity. Adobe does not publish CS6's formula, so this is an approximation.
- The Difference rendering goes away. In Front, Behind and the mode names are
  unchanged.

## Capabilities

### Modified Capabilities

- `imaging/liquify-filter`: what the Blend backdrop mode draws.

## Impact

- `crates/pictura-app/cpp/liquify_canvas.cpp`: the composition mode.
- Preview only; committed pixels do not change. No new dependency.
