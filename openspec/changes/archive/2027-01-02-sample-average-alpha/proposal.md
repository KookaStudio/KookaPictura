## Why

A Sample Size average beside transparent pixels reads darker than the visible
color: one opaque red pixel and one fully transparent pixel average to R 127.
The means add straight RGB, so a transparent pixel counts as its hidden color,
usually black. Issue #2086, raised in the review of #2084.

## What Changes

- Sample Size averages weight color by alpha, so only visible color counts.
- An area with no visible pixel samples nothing: the Eyedropper keeps its color,
  hidden RGB included, and the Info panel reads zeros.
- The Eyedropper, the Info panel's readouts, and the color samplers share the
  rule, for 8-bit and 32-bit values and for Match Color's preview.
- The documentation records the rule as an approximation of CS6.

## Capabilities

### Modified Capabilities

- `tools/tool-framework`: how the Eyedropper averages transparent pixels.
- `ui/info-sample-size-gamut`: the same rule for the Info panel's readouts.
