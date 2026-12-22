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
the whole-layer pass. The served value also keeps the blocks themselves.

The GPU replays every pass as a region-wide dispatch with a region-sized mask,
so a region composite there merges the `i`-th pass of each group of every
block into one pass over the region (`blocks::merged_over`): a pixel belongs to
one block, so it still meets that block's passes in order, and a block with
fewer passes contributes alpha 0. Colour is merged as the 8-bit word the GPU
packs, so the merge is exact for the GPU. If blocks disagree on a slot's blend
mode the stitched passes are replayed as they are, and the GPU estimate counts
every one of them, so an oversized plan declines to the CPU. Whole-document
GPU composites are not merged (that would allocate whole-layer planes); they
count every pass too.

512 px keeps the reach overhead small (a 30 px reach adds ~25 % area) while a
1:1 viewport touches about fifteen blocks.

## Footprint key

A block key hashes the pass key with its plane idents replaced (effects
digest, global light, the content key's other parts), the block coordinates,
and a footprint of the layer's planes. For a pixel layer (no smart object,
type, fill or adjustment content) whose channel planes and mask plane are
tiled single-channel planes, the footprint key replaces each plane's ident with
the generations of the plane's tiles that meet the block grown by the change
reach (mapped into the plane's own rectangle); a feathered raster mask's
plane uses that rectangle grown further by the feather's reach, since the build
samples the feathered plane. A tile write replaces its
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
for a ten-pass layer). Blocks are cache entries with their own share, half the
byte budget: retaining a block evicts the least recently used blocks first, so
one large styled layer cannot flush text, smart-object or filter rasters. One
request retains blocks, in row order, only while their worst-case size fits
that share, and builds the rest as transient passes over its part, so a request
larger than the share does not evict its own earlier blocks. A whole-canvas
request holds every block's passes for the duration of that composite, as the
whole-layer build did.

## Extent

A block serves the layer's rectangle grown by the reach, or the canvas for
generated content and for Transparency Shapes Layer off, where the canvas is
the effects' source.

## Gradient stroke

A block or region build generates a gradient stroke's gradient only over the
part of its geometry (the layer's rectangle when aligned, else the document)
that the output samples, after the edge clamp, so a block does not generate a
whole-document gradient.
