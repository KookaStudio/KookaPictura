# Design

## Stroke backdrop

`pictura_render::StrokeBackdrop` holds a prefix digest and an LRU map of
256×256 document blocks of `Px` (the f32 accumulator, 16 bytes a pixel; a
block is 1 MiB). 512 px blocks made a stroke's first pass over an area stall
up to 36 ms on a block build; 256 px keeps the worst first-pass frame near
11 ms while one effect reach is still paid per frame, not per block.

`composite_region(doc, k, rect)`, `k` being the painted root layer:

1. Refuse (return `None`) unless `k > 0`, the render session's `resume_index`
   accepts `k` (root, unclipped, 8-bit RGB), and `rect` is a proper
   sub-rectangle inside the document. Refuse when the blocks covering `rect`
   exceed the budget.
2. Hash `prefix_digest(doc, k, 0, document)`. A different digest clears every
   block: any pixel, property, order, global-light or pattern change below `k`
   invalidates.
3. Build every missing block in one prefix composite over the missing blocks'
   bounding rectangle (`CompositePlan::build_prefix`, effect region = that
   rectangle), so one effect reach is paid per frame, not per block, then slice
   it into blocks.
4. Copy the covering blocks into a canvas over `rect`, then composite
   `layers[k..]` with `CompositePlan::build_suffix` exactly as the render
   session's level-0 preview does, and return `into_pixel_buffer()`.

Exactness rests on two existing contracts: a bounded effect region builds the
same pixels as the whole-layer pass (`layer-source-cache`: "Effect passes build
for the composite region"), and prefix + suffix equals the whole composite
(`render-session`: backdrop oracle tests).

### App wiring

The view owns one `Arc<Mutex<StrokeBackdrop>>` and, outside the lock, the
armed resume index. `begin_stroke` arms it with the root index of a layer
stroke's path (mask strokes disarm it); `end_paint` disarms it after the
commit refresh, and every cancel disarms it in `cancel_stroke_session`.

- On a large document a brush frame only marks tiles stale; the tile job the
  canvas then starts carries the backdrop handle, and its level-0 source reads
  through it while painting (`job_display_region`). One job runs at a time and
  reads its chunks in turn, so the worker locks the backdrop for each read.
- `refresh_display_rect` (small documents, the commit) serves a CPU, non-mask
  region from it, patching an authoritative composite as `refresh` would. The
  GUI thread only `try_lock`s: when the worker holds the backdrop it composites
  plainly instead of waiting. `build_now` and the snapshot jobs pass none.

The blocks stay resident between strokes (bounded by the budget), so a second
stroke on the same layer starts warm; the digest keeps them correct.

## Budgets

`Governor::render_cache_budget()` = ceiling / 8, clamped to 64 MiB–1 GiB, or
256 MiB without a ceiling. `set_memory_usage_percent` (startup and the
Preferences dialog) applies it to the layer-source cache via
`pictura_render::set_source_cache_budget`, which evicts down at once; the
stroke backdrop reads it when armed.

## Alternatives rejected

- Per-effect pass caching: at 73.6 MP nine passes need ~4.6 GB, so toggling
  one effect would still rebuild the others.
- Compact (u8/u16) pass alpha: changes output bits.
