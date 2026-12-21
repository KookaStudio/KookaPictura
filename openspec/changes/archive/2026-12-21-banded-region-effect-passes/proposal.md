# Proposal

## Why

Issue #1932. A canvas-sized layer with a layer-effect stroke makes a 500×500
`pictura_render::composite(CompositeRequest::region(..))` take about 230 ms on a
4000×4000 document (release build). The region is tall enough to take the banded
compositor, whose plan always builds each layer's effect passes for the whole
layer (`effect_region = None`), so every region read pays for the layer instead
of the region plus the effect pad.

## What Changes

- A banded sub-region composite builds its effect passes for the requested
  region, once for the composite, and replays them into every band.
- A banded sub-region reuses a ready whole-layer pass when one exists and
  otherwise builds transient region-bounded passes, matching the non-banded
  sub-region path.
- A full-canvas banded composite keeps building and retaining the cached
  whole-layer pass.

## Measured result

4000×4000, CPU, release build (`move_gesture_profile`), canvas-sized styled
layer:

| Case | Before | After |
|---|---|---|
| one 500² region composite | ~230 ms | 0.3 ms |

## Not in this change

The Move preview and stroke-build changes are already shipped in #1935 and
#1937. This change only bounds the banded region effect build.

## Capabilities

### Modified Capabilities

- `compositing/layer-source-cache`: banded sub-region effect passes are bounded
  to the requested region instead of the whole layer.
- `compositing/composite-plan`: banded preparation resolves effect passes for
  the composite's effect region and keeps region-bounded passes transient.
