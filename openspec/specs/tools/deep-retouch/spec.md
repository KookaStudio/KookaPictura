# tools/deep-retouch Specification

## Purpose

Allow focus and smudge strokes to edit retained high-depth pixels without losing native precision.

## Requirements

### Requirement: Retouch strokes at high depth

Blur, Sharpen and Smudge SHALL accept 16- and 32-bpc raster targets, edit authoritative native planes where present, and restore changed samples on cancellation.

#### Scenario: Direct tool invocation
- **WHEN** each tool starts on an eligible 16- or 32-bpc layer and the user cancels
- **THEN** the bridge accepts the stroke and leaves pixels and history unchanged

#### Scenario: Fine colour changes
- **WHEN** the three tools edit a 16-bit edge with contrast below one display step
- **THEN** native values and dirty bounds reflect the edit and cancellation restores the originals

#### Scenario: Signed HDR colour
- **WHEN** the three tools work across negative and above-white float colours
- **THEN** results retain out-of-range colour, the display mirror follows the native planes and cancellation restores the originals

#### Scenario: Sample All Layers at native depth
- **WHEN** Blur or Smudge samples a floating-point composite brighter than display white
- **THEN** the stroke uses the sampled brightness without byte clipping

#### Scenario: Live Smudge pickup
- **WHEN** Sample All Layers smudges across a partially transparent native target below another layer
- **THEN** each pickup uses the current composite in layer order and cancellation restores colour and transparency
