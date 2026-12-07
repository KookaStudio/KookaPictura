# Design: brush-texture-dual-sets

## Where each set acts

A dab pixel's coverage `cov` goes through, in order:

1. **Dual Brush** — `cov` is combined with the secondary coverage by the Dual
   mode; where no secondary stamp covers, `cov` becomes 0, so paint stays in
   the intersection whatever the mode.
2. **Texture Each Tip** — `cov` is textured at the dab's own depth.
3. Accumulation into the stroke's coverage (unchanged).
4. **Wet Edges** (unchanged), then **Texture** when Each Tip is off, at the
   fixed Depth, then **Noise**, then the pencil grain (unchanged).

Texture and Noise are keyed to document pixels, so the pattern holds still
across strokes and layers.

## Texture math (approximated)

The pattern's luma (transparent counts as a peak) is inverted when asked, then
`h' = clamp((h − 0.5)·(1 + contrast/100) + 0.5 + brightness/150)`. The tile is
sampled nearest-neighbour at `scale` and repeats. A mode blends `cov` with
`h'` by the standard separable formula; Depth mixes the result over the plain
coverage, so 0 % is a no-op and 100 % Multiply leaves `h' = 0` unpainted.
Height and Linear Height paint where `h' + cov ≥ 1`, as a step and as a short
ramp. Each Tip draws a per-dab depth between Minimum Depth and Depth from the
Depth Control and Depth Jitter.

The patterns are the eight generated ones in `pictura_paint::pattern`; the
stroke resolves the tile itself, so the layer, mask, and Quick Mask paths need
no new plumbing.

## Dual Brush

A `DualTrail` runs its own `DabPlacer` at the secondary spacing along the same
path and expands each placement into Count stamps scattered across the path
(both axes when asked), from its own seed so the primary jitter is unchanged.
A primary dab reads the stamps of the current and previous sample whose box
meets its own.

The secondary tip is one of the panel's round tips (size and hardness).
CS6's Flip is not offered: a round tip is symmetric, so flipping it changes
nothing. It belongs with sampled secondary tips (follow-up issue).

## Noise and Smoothing

Noise moves the accumulated coverage by up to ±50 % of `4·a·(1 − a)` with a
fixed per-pixel hash, so only soft coverage changes. Smoothing feeds the
placer a cubic Hermite curve from the last sample to the new one, with the
Catmull-Rom tangent at the start and the chord at the end: corners round,
collinear input stays straight, and nothing lags a sample.

## Presets and Protect Texture

A built-in preset carries no texture or second tip, so applying one turns both
sets off and resets Texture's values unless the set is locked. Protect Texture
keeps the pattern and scale through that reset. Library (sampled) presets keep
their current behaviour of leaving dynamics alone.

## GPU and preview

`Dynamics::is_default()` already sends a non-default block to the CPU stroke;
Noise and Smoothing join Wet Edges in the GPU gates. The reduced-level preview
of a large brush shows Wet Edges only — the exact stroke adds Texture, Dual
Brush, and Noise when it commits (marked `ponytail:`).
