# Design

## Bounded banded effect passes

`CompositePlan::build_banded` and `build_banded_for_test` passed
`effect_region = None` to `plan_layers`, which asks effect preparation to build a
whole-layer pass. For a tile or streamed band this can build a pass covering the
entire document even though the composite only reads a small clip. Compute the
effect region as `Some(clip)` whenever the clip is not the whole document and
pass it through the plan. Whole-document composites keep the existing cached
whole-layer path.

## Non-blocking painting tiles

`tiles_sync` controls whether `tile_crop` builds missing tiles on the caller's
thread. Its old `|| self.painting()` exception sent every live stroke on a large
document through synchronous tile construction. Remove the exception: small
documents still build synchronously, and large or forced-async documents present
stand-ins and build exact tiles on the worker.

## Histogram snapshot safety

`LevelSnapshotJob` builds its requested level from a local cache snapshot. A
`TileJob` whose local snapshot lacks finer source tiles falls back to the
level-0 display closure, which composites the document (and its effects) over the
whole level. Before creating the job, check that some finer level has every tile
current and cached. If not, return `None`; `histogram_start` then returns the
ticket without starting a job, leaving the panel's existing data in place. A
large document with a current whole finer level still folds exact tiles on the
worker; small documents retain `level_snapshot`.

## Effect pass work

`apply_mask` returns immediately when both resolved raster and vector gates are
the `None` variant. `content_matte` fills independent matte rows in parallel,
and `build_drop_shadow` writes its constant-colour alpha rows in parallel via
`PassWriter::alpha_mut()`. The arithmetic and output bytes are unchanged.
