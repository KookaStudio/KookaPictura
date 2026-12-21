## MODIFIED Requirements

### Requirement: Effect passes build for the composite region

A non-banded sub-region composite SHALL reuse an already-ready whole-layer
effect pass whose content key matches the current layer and document, unless
the pass build reads the document pattern library. Reuse SHALL replay only the
intersection with the requested region, without copying the whole pass or
compositing the full document. A region's ready-pass probe SHALL NOT initiate
or wait for a whole-layer build and SHALL NOT create a cache entry on a miss.
An absent, evicted, oversized-and-unretained, or still-building whole-layer
pass SHALL cause a transient region build.

For such a transient build, the compositor SHALL build each enabled effect
pass over the requested region grown by that effect's build reach, and the
resulting pass SHALL equal the same rectangle of a pass built over the whole
layer, byte for byte. The build reach SHALL be the effect's summed stage
support plus its sample offset where the effect reads a shifted sample: drop
shadow and inner shadow grow by `reach + |ox| + |oy|`, satin already includes
its offset in its pad. The build SHALL sample the layer content, the raster
mask, and the vector mask only over that grown region, or over one shared
per-layer region that covers every enabled family's reach, and SHALL clip
every newly built pass output to the requested region. A gradient or pattern
overlay's newly generated source buffer SHALL likewise cover only the region
its pass covers.

A full-canvas composite SHALL keep reusing the content-keyed cached pass.
Newly built non-banded sub-region passes SHALL be transient and SHALL NOT be
retained in the shared cache, so a stroke cannot evict other layers' sources.
A banded sub-region composite SHALL likewise build each layer's effect passes
for the requested region, once for that composite, reusing a ready whole-layer
pass when one exists and otherwise building transient region-bounded passes
without retaining them; it MUST NOT build whole-layer passes for a sub-region.
A full-canvas banded composite SHALL keep building and retaining the cached
whole-layer pass. Pattern-driven passes SHALL continue rebuilding without
whole-layer pass reuse. A painted channel or edited mask SHALL invalidate reuse
of its prior content's passes; unchanged layers MAY reuse their ready passes
during the same gesture. Both reused and transient region output SHALL equal
the full composite's slice.

#### Scenario: A region pass equals the full pass

- **WHEN** a document with a drop shadow, outer glow, inner shadow, inner glow,
  stroke, satin, bevel, and color, gradient, and pattern overlay is composited
  over a sub-region and whole
- **THEN** every pixel of the region composite equals the same pixel of the full
  composite, for every effect family

#### Scenario: A full composite still reuses its cached pass

- **WHEN** an unchanged styled document is composited whole twice
- **THEN** the second composite reports a pass-cache hit and rebuilds no effect
  pass

#### Scenario: A stroke present rebuilds only the dab and its reach

- **WHEN** a dab is painted on a canvas-sized layer carrying a layer style and
  the dab's non-banded present region is composited without a ready pass for
  the new content
- **THEN** each pass is built over the present region grown by its reach, not
  over the layer, and the composited pixels equal the same slice of a full
  composite

#### Scenario: An overlay source is bounded by the region

- **WHEN** a canvas-sized layer carries a gradient or pattern overlay and a
  non-banded sub-region is composited without a reusable whole-layer pass
- **THEN** the overlay's source buffer covers only the pass's region and the
  result equals the full composite's slice

#### Scenario: A banded sub-region reuses one pass

- **WHEN** a tall sub-region is composited in bands with a purged cache
- **THEN** one region-bounded pass per styled layer is built and replayed into
  every band, no whole-layer pass is built or retained, and the output equals
  the whole composite

#### Scenario: A sub-region pass is not retained

- **WHEN** a short or tall sub-region composite runs
- **THEN** the shared cache does not gain a pass entry for that region

#### Scenario: A warm short region reuses the full pass [rep_warm]

- **WHEN** a whole composite has cached an unchanged non-pattern styled
  layer's passes and a non-banded sub-region is composited
- **THEN** the region reuses those passes, builds no effect passes, and equals
  the corresponding full-composite slice

#### Scenario: A cold short region stays bounded [rep_cold]

- **WHEN** no ready whole-layer pass exists for a non-pattern styled layer
  and a non-banded sub-region is composited
- **THEN** it builds only transient bounded region passes, creates no
  whole-layer pass entry, and equals the full-composite slice

#### Scenario: An in-flight whole-layer pass does not delay a region [rep_inflight]

- **WHEN** a whole-layer pass build is in flight and a non-banded region of
  the same layer is requested
- **THEN** the ready-pass probe returns a miss without waiting for that build,
  and the transient region result equals the full-composite slice

#### Scenario: Paint and mask edits reject warmed prior content [rep_edit]

- **WHEN** a whole composite has warmed a styled layer's passes and its
  channel or raster mask is subsequently edited before a short region present
- **THEN** each edit causes fresh bounded region passes rather than reuse of
  prior-content passes, and the output equals a fresh full-composite slice

#### Scenario: Pattern edits remain fresh [rep_pattern]

- **WHEN** a pattern-driven styled layer is composited whole and over short
  regions before and after editing its referenced document pattern
- **THEN** each region builds transient passes using the current pattern,
  equals its current full-composite slice, and retains no pass entry

### Requirement: Cache lookups on the worker pool never wait on an in-flight build

A layer-source cache lookup that runs on a rayon worker SHALL NOT block on a
build of the same key that another lookup has started, on any thread, because a
build may run parallel work on the same pool. Such a lookup SHALL build the
artifact itself; when several lookups of one key build concurrently, the first
published artifact SHALL be the one every caller receives and the one the cache
retains. A lookup outside the pool SHALL wait for an in-flight build of its key
instead of building a duplicate, and a build that panics SHALL release its
claim so a later lookup of the key builds it. A banded composite SHALL still
build each layer's effect passes exactly once before the bands execute, over
the whole layer for a full-canvas composite and over the requested region for a
sub-region composite.

#### Scenario: A same-key lookup run mid-build completes [lsc_steal]

- **WHEN** a pool worker building a cached artifact runs a queued job that looks
  up the same key before the build finishes
- **THEN** both lookups complete, and both return the same published artifact

#### Scenario: A same-key lookup in a stolen half of the build completes [lsc_steal_cross]

- **WHEN** a build joins on parallel work, another pool worker runs the joined
  half, and that half looks up the key being built while the build waits for it
- **THEN** both lookups complete, and both return the same published artifact

#### Scenario: Concurrent lookups outside the pool build once [lsc_dedupe]

- **WHEN** eight threads outside the worker pool look up one missing key at the
  same time
- **THEN** the artifact is built exactly once

#### Scenario: A panicked build does not wedge its key [lsc_panic]

- **WHEN** a lookup's build panics
- **THEN** the panic reaches that caller, and the next lookup of the key builds
  and returns the artifact

#### Scenario: A crafted huge glow composites in bands without hanging [lsc_huge_glow]

- **WHEN** a 512×512 document with an inner glow of size and choke `1e30` is
  composited in bands on the shared pool
- **THEN** the composite finishes within 15 seconds and leaves every pixel
  outside the layer equal to the plain composite

#### Scenario: A cold banded composite builds one whole-layer pass [lsc_band_once]

- **WHEN** a tall sub-region of a styled document is composited in bands with a
  purged cache
- **THEN** the layer's region-bounded pass is built exactly once, no whole-layer
  pass is retained, and the output equals the whole composite
