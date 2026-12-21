## MODIFIED Requirements

### Requirement: Banded preparation permits concurrent layer-effect builds

Before rendering any band, a banded CPU composite SHALL prepare the effect
passes of its visible layers, including descendants of visible groups, over the
composite's effect region: the whole layer for a full-canvas composite, and the
requested region for a sub-region composite, making independent layer builds
eligible for concurrent execution when multiple workers are available. Actual
build intervals need not overlap for arbitrary workloads or worker schedules.
Preparation SHALL preserve the document's layer and effect stacking order and
SHALL resolve each layer once for that composite. Hidden layers and descendants
of hidden groups MUST NOT have their effects built. A single-worker execution
SHALL complete with the same output.

#### Scenario: Two independent styled layers build concurrently [pep_overlap]

- **WHEN** a controlled cold banded test contains two visible styled layers with
  distinct effect-pass cache keys, executes on a dedicated two-worker pool, and
  synchronizes actual build entry with a bounded rendezvous
- **THEN** the effect-pass build intervals overlap before the first band renders
- **AND** each layer's effect passes are built once for that composite

#### Scenario: Visible group descendants participate [pep_nested]

- **WHEN** a controlled cold banded test contains two styled descendants of
  visible groups with distinct effect-pass cache keys, executes on a dedicated
  two-worker pool, and synchronizes actual build entry with a bounded rendezvous
- **THEN** their effect-pass build intervals overlap and each layer resolves once
- **AND** the composite equals the single-canvas composite byte for byte

#### Scenario: Hidden subtrees do no effect work [pep_hidden]

- **WHEN** a banded composite contains a hidden styled layer and a hidden group
  with a styled child whose own visibility is enabled
- **THEN** no effect passes are built for either hidden layer or the child
- **AND** the pixels equal the composite with those hidden subtrees removed

#### Scenario: One worker completes exactly [pep_one_worker]

- **WHEN** a cold banded composite with multiple styled layers runs with only
  one worker
- **THEN** it completes without waiting for another worker and equals the
  single-canvas composite byte for byte

### Requirement: Parallel preparation preserves effect reuse and exact pixels

A full-canvas banded composite SHALL retain each layer's resolved whole-layer
effect passes through the lifetime of that composite and replay them without
rebuilding or looking them up again per band, even when the shared cache cannot
retain them. An unchanged subsequent full-canvas composite SHALL reuse passes
still resident in the shared cache. A banded sub-region composite SHALL retain
its region-bounded effect passes for the lifetime of that composite, reuse a
ready whole-layer pass when one exists, and otherwise build transient
region-bounded passes without retaining them in the shared cache. Each visible
layer SHALL resolve its passes at most once for that composite; this does not
require one physical build per layer when cache keys are shared. Shared-key
lookups SHALL preserve the existing non-waiting worker behavior, allowing
duplicate in-flight builds and returning the first published artifact while that
cache entry remains resident. An edited layer SHALL rebuild its invalidated
passes through the existing content identity rules. Full and tall sub-region
banded output SHALL remain byte-identical to the corresponding single-canvas
output, including layer order, blend modes, masks, and clipping. Non-banded
entry points SHALL retain their existing layer-resolution scheduling and
region-pass behavior.

#### Scenario: Cold and warm banded composites reuse passes [pep_reuse]

- **WHEN** a multi-layer styled document whose layers have distinct effect-pass
  cache keys is composited in bands cold and then unchanged with its passes
  resident in the cache
- **THEN** each distinct pass key builds once for the first composite and zero
  times for the second, and the outputs are byte-identical

#### Scenario: Evicted passes remain available to every band [pep_eviction]

- **WHEN** a cold banded composite has styled layers with distinct effect-pass
  cache keys and passes exceeding the shared cache's retention budget
- **THEN** each distinct pass key builds once for that composite and every band
  reuses them, producing the same pixels as a single-canvas composite

#### Scenario: Shared-key layers complete with exact output [pep_shared_key]

- **WHEN** two visible styled layers share a cold effect-pass cache key and a
  banded composite prepares them on a multi-worker pool with sufficient budget
  to retain that entry
- **THEN** the composite completes without workers waiting on an in-flight build,
  each layer resolves once, and both receive the same published pass artifact
- **AND** either a cache hit or duplicate in-flight builds is accepted, no band
  performs another lookup or build, and the pixels equal a single-canvas composite

#### Scenario: A changed style rebuilds only the changed layer [pep_invalidate]

- **WHEN** one of two styled layers with distinct effect-pass cache keys changes
  its effect parameters after a warm banded composite while the unchanged
  layer's passes remain resident
- **THEN** only the edited layer's effect passes rebuild
- **AND** the result equals a purge-then-composite of the edited document

#### Scenario: Full and tall sub-region output remain exact [pep_exact]

- **WHEN** a document with multiple styled layers, raster and vector masks,
  clipping, and groups is composited in bands over its full extent and an offset
  sub-region taller than two bands
- **THEN** both outputs equal the matching pixels of the single-canvas composite
- **AND** the sub-region builds region-bounded passes, and parallel and serial
  preparation produce identical bytes

#### Scenario: Non-banded preparation keeps its scheduling [pep_scope]

- **WHEN** the renderer uses an ordinary single-canvas, short-region,
  native-depth, or render-session plan entry point without dispatching to banding
- **THEN** layer resolution uses its existing sequential traversal
- **AND** a non-banded sub-region still builds transient region-sized effect passes
