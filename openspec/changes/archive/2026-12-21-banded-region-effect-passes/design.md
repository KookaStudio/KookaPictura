# Design

## Banded effect region

`CompositePlan::build_banded` previously passed `effect_region = None` to every
layer, which builds and caches whole-layer passes. That is right for a
whole-canvas banded composite, whose bands together cover the whole layer, but
wrong for a tall sub-region: the plan is built once for the region and its
passes are replayed clipped into each band.

The banded plan now derives its effect region from the clip: `None` when the
clip is the whole document, otherwise `Some(clip)`. This routes a sub-region
through the existing `effect_passes_with(.., Some(region), ..)` behavior: reuse
a ready whole-layer pass when resident, otherwise build transient passes bounded
to the region without inserting them into the shared cache. Whole-document
banded composites keep the content-keyed cached whole-layer pass.

The band canvases inherit the same effect region, and `stream_region` keeps
building its banded plan once for the full requested region, so every band still
replays the same pass and the output remains byte-identical.
