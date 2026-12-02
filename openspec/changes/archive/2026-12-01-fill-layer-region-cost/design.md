# Design

## Cause

`composite_gradient_fill` called `gradient_rgba(w, h)` for the layer's whole
rect on every call, then read the rows of the canvas it was given. The CPU
compositor calls a layer once per band (64 rows, `composite_banded`) and once
per tile or dirty region, so a canvas-sized gradient was generated
`ceil(height / 64)` times per composite, and a 64 × 64 brush region paid for
the whole layer.

`fill_layer_composite_profile` (release build, CPU compositor, aarch64 Asahi
host), before the change:

| 4000 × 3000 | whole | 256² tile | 64² region |
|---|---|---|---|
| no fill layer | 14 ms | 0.16 ms | 0.06 ms |
| Gradient Fill | 2.82 s | 304 ms | 109 ms |
| Pattern Fill | 286 ms | 1.6 ms | 0.12 ms |
| Solid Color Fill | 230 ms | 1.9 ms | 0.17 ms |
| Levels | 125 ms | 1.2 ms | 0.13 ms |
| Curves | 138 ms | 0.9 ms | 0.12 ms |

Only the gradient's cost scales with the layer's area instead of the region's.
Pattern, Solid, Levels, and Curves show the ordinary per-pixel blend cost and
share no cause with it.

## Change

The gradient fill now intersects the canvas with its content box (the box
`composite_solid_fill` already uses, or the whole rect for a no-mask pass) and
generates that sub-rectangle with `gradient_rgba_region`, whose samples are
already proven equal to the full buffer's slice. The geometry still comes from
the full rect, so output is unchanged: inside the box the samples are the same,
and outside it the mask is zero, which leaves the backdrop untouched.

## Not changed

A document with a Pattern Fill layer is composited on one canvas instead of in
bands (`composite_region::banded` refuses any stack whose effect pass reads the
pattern library). The profile shows it costs no more than a banded Solid Color
Fill, so this change keeps that rule.

The GPU path already rasterizes only the content box with
`gradient_rgba_region` and caches it (`fill_source`).
