# Proposal

## Why

Issue #1944 follow-up: on a large 13583×5417 document, enabling several layer
effects on one layer makes the canvas take about 14.7 s to finish rendering
after an edit, with a “Rendering…” indicator. The work had three causes:

- The display tile builder's solid-block probe (`CompositeSolid::new`) built a
  whole-document banded composite plan. For a styled layer that built every
  whole-document effect pass merely to ask whether a block is one colour, adding
  a full-document multi-effect build to each tile job (about 3.7 s on the
  reported document) and duplicating the actual tile render.
- A coarsest-level tile requested with no finer cached tiles composited its
  whole footprint from the source; a later fit-level request then composited
  the document again. Expanding the coarsest request into its children caches
  the finer level and lets the coarsest tile fold from it.
- Effect pass builders and emit loops were serial, and gradient/pattern overlay
  generation was serial. Multiple effects therefore left most of the CPU idle.

## What Changes

- A styled document declines the layer-backed solid-block probe, so tile jobs
  never build whole-document effect passes just to answer uniform-block
  questions. Stored-composite and unstyled probes keep the existing shortcut.
- A coarsest-level key with no cached finer tiles is expanded into the tiles one
  level below before building; the finer tiles are cached and the coarsest tile
  folds from them.
- Independent effects of one layer build concurrently; overlay, shadow, glow,
  satin and stroke row emission and gradient/pattern tile generation run in
  parallel; Normal-mode opaque blends take an exact fast path. Outputs remain
  byte-identical.

## Measured result

13583×5417 document with all ten layer effects enabled, after a layer opacity
edit (`profile` helper on the headless app):

| Measurement | Before | After |
|---|---|---|
| Worker settle after edit | 14.7 s | 5.85 s |
| Fit-level tile job | 9.14 s | 5.26 s |
| Coarsest-level job after fit level | 4.03 s | 1.7 ms |
| Same document with Drop Shadow only | 2.67 s | 1.97 s |

A standalone composite benchmark on the same document improved from 9.96 s to
about 3.0 s for a 256² level-5 tile and from 3.93 s to about 1.14 s for a 256²
level-4 tile.

## Capabilities

### Added Capabilities

- `compositing/uniform-tile-shortcuts`: styled documents decline the
  layer-backed solid-block probe without building effect passes.
- `compositing/coarse-tile-folding`: a coarsest request with no cached finer
  tiles expands to the level below and folds.
- `compositing/layer-effects`: independent effects of one layer build in
  parallel with byte-identical output.
