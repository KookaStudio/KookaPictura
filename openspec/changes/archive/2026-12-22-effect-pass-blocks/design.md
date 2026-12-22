# Design

## Block passes

`effect_passes_with` decides per call: when the layer's estimated whole-layer
pass bytes (effect bounds area × enabled passes × 7 bytes, alpha plus per-pixel
colour) exceed a quarter of the layer-source budget, the request is served from
blocks. Otherwise the existing path is unchanged (one retained whole-layer pass,
transient region passes on a miss).

Blocks are 512 px cells of the document grid, clipped to the canvas. For a
request (a region, or the whole canvas), every block meeting it is looked up in
the layer-source cache under `Kind::PassBlock`; missing blocks are built in
parallel, each by `build_layer_passes(.., Some(block_rect), ..)`. The existing
region build reads content within the region grown by the effects' change
reach and clips every pass to the region, and region composites are already
tested byte-identical to whole composites. So a block's passes are exactly the
whole-layer passes restricted to the block.

A request covering less than a quarter of a missing block (a brush frame's
dab) builds transient passes over just its part of that block, as the plain
region path does, and retains nothing: painting invalidates the block again on
the next dab, so building the whole block per frame would cost more than the
region did. A resident block is still used.

The served `LayerPasses` concatenates the blocks' groups in block order. Blocks
are disjoint, `planes::apply` clips each pass to the canvas, and passes within a
block keep their order, so each pixel sees the same passes in the same order as
the whole-layer pass. `LayerPasses::depth` records the most passes one block
holds, which the GPU plan uses for its per-pixel estimate instead of the
concatenated length.

512 px keeps the reach overhead small (a 30 px reach adds ~25 % area) while a
1:1 viewport touches about fifteen blocks.

## Footprint key

A block key hashes the pass key with its plane idents replaced (effects
digest, global light, the content key's other parts), the block coordinates,
and a footprint of the layer's planes. For a pixel layer (no smart object,
type, fill or adjustment content) whose channel planes and mask plane are
tiled single-channel planes, the footprint key replaces each plane's ident with
the generations of the plane's tiles that meet the block grown by the change
reach (mapped into the plane's own rectangle). A tile write replaces its
generation, so a dab invalidates only blocks whose footprint covers it.
Anything else (a flat plane, vector-mask content, extra blocks, a smart object)
falls back to the whole content key, which is still correct but invalidates
every block on an edit.

## Shared planes

`EffectPass` holds `alpha: Arc<Vec<f32>>` and `EffectColor::PerPixel(Arc<PixelBuffer>)`
and derives `Clone`. The writer keeps owning its buffers until `finish`. The one
post-build mutation (`apply_output_masks`) runs while the planes are unique and
uses `Arc::make_mut`.

## Memory

A block holds at most ~7 bytes per pixel per pass (≈ 1.8 MB per pass, ≈ 20 MB
for a ten-pass layer). Blocks are ordinary cache entries, evicted least recently
used under the existing byte budget. A whole-canvas request holds every block's
passes for the duration of that composite, as the whole-layer build did.
