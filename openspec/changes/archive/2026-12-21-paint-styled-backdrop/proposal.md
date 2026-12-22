# Proposal

## Why

Issue #1944. On a 13583×5417 RGB document whose full-canvas "Background copy"
layer carries nine layer effects, painting on the layer above it is choppy, and
showing or hiding an effect takes up to 7 s to finish rendering.

Effect passes live in the process-wide layer-source cache, capped at a fixed
256 MiB. One whole-layer pass on that canvas is 300–500 MB (f32 alpha plus
per-pixel colour), so the nine passes (several GB) are never retained. Every
brush frame therefore composites the whole stack over the dab region and
rebuilds all nine effects beneath it, although nothing below the painted layer
changes during the stroke. On a large document the brush frame only marks the
display tiles under the dab stale; the tile worker then rebuilds each one from
its whole level-0 footprint, styled layer and all, on every frame. The fixed
budget also ignores the Memory Usage preference, so a host with plenty of
memory cannot keep mid-size documents' passes either.

## What Changes

- A stroke backdrop: while a layer stroke on an unclipped root layer is live
  (and through its commit refresh), the composite of the layers below the
  painted layer is kept in 256 px document blocks. A brush frame's region
  refresh and the tile worker's level-0 reads copy the cached blocks and
  composite only the painted layer and the layers above it. The result is
  byte-identical to the plain region composite; any change below the painted
  layer invalidates every block.
- The layer-source cache budget and the stroke-backdrop budget follow the
  Memory Usage preference: each takes one eighth of the memory ceiling,
  between 64 MiB and 1 GiB, and 256 MiB when the host reports no ceiling.

## Capabilities

### New Capabilities

- `compositing/stroke-backdrop`: the block cache below a painted root layer.

### Modified Capabilities

- `compositing/layer-source-cache`: the byte budget follows Memory Usage.

## Impact

- `crates/pictura-render`: new `stroke_backdrop` module; a budget setter on the
  layer-source cache; `render_session` shares its prefix digest and resume check.
- `crates/pictura-core`: `Governor::render_cache_budget`.
- `crates/pictura-app`: the view arms the backdrop at a layer stroke's begin,
  serves CPU region refreshes from it, and disarms it after the commit; Memory
  Usage applies both budgets.
## Measured result

13583×5417 RGB document, a varied base, a full-canvas striped copy with nine
effects, and a top layer painted at view level 2 (25 %): 80 brush frames of a
24 px dab, timing the tile job that rebuilds the level-2 tiles each frame
dirties (`dev-app` profile, same machine):

| Effect size | Without backdrop p50 / p95 | With backdrop p50 / p95 | 80 frames |
|---|---|---|---|
| defaults | 61.7 / 83.9 ms | 6.0 / 31.0 ms | 5.47 s → 0.77 s |
| 30 px | 57.5 / 77.0 ms | 6.9 / 27.6 ms | 4.86 s → 0.83 s |

A 6000×4000 render-crate replay of a 60-frame stroke: first pass over an area
6.3–6.5 ms/frame with or without the backdrop (worst 11 ms with 256 px blocks,
36 ms with 512 px blocks, which is why the block is 256), revisits 0.28 ms
against 6.5 ms.

The headless `profile-tools.py` brush scenario does not exercise this path: an
offscreen canvas requests no tiles, so no tile job runs during its stroke.

- Follow-up (not in this change): rendering effects at the presented level for
  a fast toggle preview.
