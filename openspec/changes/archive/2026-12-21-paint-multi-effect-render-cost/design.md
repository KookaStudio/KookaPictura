# Design

## Solid probe without effect passes

`CompositeSolid::new` builds `CompositePlan::build_banded(doc, whole)` to answer
uniform-block questions. `plan_node` resolves each visible layer's effect passes
eagerly; for a whole-document clip a styled layer builds whole-document passes.
For a large document with ten effects this happens on every display tile job,
even when the job only folds cached tiles or builds a bounded region.

Return `None` from `CompositeSolid::new` when any layer (recursively) carries a
layer style. The display builder then composites the source normally; the
existing stored-composite and unstyled solid shortcuts remain. Correctness is
unchanged because the probe is an optional fast path.

## Coarsest expansion

`expand_coarsest_keys` adds the four tiles one level below each coarsest key
before `build_keys`. Building those children covers the same level-0 footprint
as building the coarsest tile directly, and caches the finer level so a
following fit-level request reuses it; the coarsest key then folds from the
children. This is applied only in the worker `TileJob` path.

## Parallel effect work

`build_layer_passes` collects enabled effects into ordered `EffectTask`s and
builds them with `par_iter` when more than one is present; results are combined
in original order into below/fold/above groups. Row emission in overlays,
shadows, glows, satin and strokes uses per-row parallel writes (including a
per-pixel writer row view in `PassWriter`), and gradient/pattern tile generation
parallelizes rows. `blend_parts_row_fill` takes an exact Normal-mode fast path.
All arithmetic and pixel results are unchanged.
