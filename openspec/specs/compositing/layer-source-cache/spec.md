# compositing/layer-source-cache Specification

## Purpose
Caches the expensive per-layer render sources (embedded smart objects, smart
filter chains, type rasters, decoded layer effects, and effect passes) by content
identity, so repeated and partial composites reuse them while producing exactly
the same pixels as an uncached render.

## Requirements

### Requirement: Cached rendering is byte-identical to uncached rendering

The renderer SHALL produce identical pixels whether a source or effect pass is
built fresh or reused from the cache. A composite run after a cache purge and the
same composite run against a warm cache SHALL be byte-for-byte equal for every
document the oracle suites cover. The smart-filter geometry fix SHALL change only
region output: a full composite SHALL remain byte-identical to the previous full
composite.

#### Scenario: Cold and warm composites agree

- **WHEN** a document with smart objects, smart filters, type layers, masks, and
  layer effects is composited once with a purged cache and once again warm
- **THEN** the two outputs are byte-identical

#### Scenario: Existing oracle suites still pass

- **WHEN** the change is applied
- **THEN** the existing composite, layer-effect, smart-object, smart-filter, and
  knockout oracle suites pass without baseline changes

### Requirement: Repeated composites reuse per-layer sources

The renderer SHALL reuse an embedded smart-object source, smart-filter chain
output, type raster, decoded effects, and effect passes across composites while
the layer's content identity and the document state that affects it are
unchanged. Effect-pass reuse SHALL apply to full-canvas composites; a non-banded
sub-region composite MAY build a transient pass instead of reusing the cached
one.

#### Scenario: A second composite hits

- **WHEN** an unchanged document containing a proxy-less smart object, a
  smart-filtered layer, a proxy-less type layer, and a styled layer is composited
  twice
- **THEN** the second composite reports cache hits for each of those layers and
  does not repeat their decode, filter, shape, or effect build work

#### Scenario: A hidden layer costs nothing

- **WHEN** a smart-object or type layer is not visible
- **THEN** its source is not decoded or cached for that composite and the
  backdrop is unchanged

### Requirement: Content changes invalidate cached sources

A cached source or effect pass SHALL be recomputed when any input that can change
its pixels changes, including the layer rect, the embedded payload, the smart
filter stack, the type model, the font registry or missing-glyph setting, the
layer mask or vector mask and its refinements, the effect descriptor, and the
document size or colour mode. A pass whose build reads the document pattern
library SHALL NOT be cached, so a pattern edit cannot serve a stale pass.

#### Scenario: Replacing smart-object contents invalidates

- **WHEN** a smart object's embedded payload is replaced and the document is
  composited again
- **THEN** the new payload is decoded and the output matches a purge-then-composite

#### Scenario: Editing text invalidates

- **WHEN** a type layer's text, style, box, direction, or the available fonts
  change and the document is composited again
- **THEN** the raster is rebuilt and the output matches a purge-then-composite

#### Scenario: Editing an effect invalidates

- **WHEN** a layer-style parameter, the effect master switch, the layer mask, or
  the layer rect changes and the document is composited again
- **THEN** the effect passes are rebuilt and the output matches a
  purge-then-composite

#### Scenario: A painted layer invalidates its region pass

- **WHEN** a dab writes a layer whose effects are on and a sub-region is
  composited
- **THEN** the pass for that region is rebuilt from the current content and
  equals a pass built from scratch

### Requirement: Region composites draw cached effects

A region composite SHALL equal the same rectangle sliced from a full composite
for every layer whose effects have a bounded reach, including smart-filtered and
proxy-less layers. The renderer SHALL NOT substitute a full-document composite
and slice when the requested region intersects a bounded effect.

#### Scenario: A styled layer's region matches the full slice

- **WHEN** a region intersecting a drop shadow, outer or inner glow, inner
  shadow, stroke, satin, bevel, or overlay is composited
- **THEN** every pixel equals the same pixel of the full composite

#### Scenario: A smart-filtered region matches the full slice

- **WHEN** a region of a layer carrying a geometric smart filter (Lens
  Correction) is composited
- **THEN** every pixel equals the same pixel of the full composite

#### Scenario: No bounded effect forces a full composite

- **WHEN** the requested region intersects a layer effect with a bounded reach
- **THEN** only the region is composited and the full document is not

### Requirement: A layer's effects descriptor decodes once per composite

For one layer in one composite, the renderer SHALL resolve its effect descriptor
at most once, regardless of how many effect families the descriptor enables or
how many times the layer's effect reaches are inspected.

#### Scenario: One decode for a multi-effect layer

- **WHEN** a layer enables a drop shadow, inner shadow, stroke, and bevel
- **THEN** its descriptor is decoded once for that composite and the same decoded
  value feeds every effect pass and the reach calculation

### Requirement: Effect passes replay without changing output

The renderer SHALL build each enabled effect into document-space passes and
replay them into a canvas rectangle through the same per-pixel blend used by an
uncached render. Pass replay SHALL preserve the effect's blend mode, colour
(constant or per-pixel), alpha, noise, and the layer's effect opacity scaling.

#### Scenario: A constant-colour effect replays exactly

- **WHEN** a drop shadow or glow pass is replayed on a canvas
- **THEN** every touched pixel equals the uncached result

#### Scenario: A per-pixel-colour effect replays exactly

- **WHEN** a gradient overlay, pattern overlay, or stroke pass is replayed
- **THEN** every touched pixel equals the uncached result

### Requirement: Banded compositing covers cached source layers

When a region is tall enough to composite in bands, the banded result SHALL equal
the whole-canvas composite for stacks containing smart objects, type layers,
smart filters, and layer effects.

#### Scenario: Banded equals whole with object layers

- **WHEN** a tall document containing a smart-filtered layer, a proxy-less type
  layer, and a styled layer is composited in bands and whole
- **THEN** the two outputs are byte-identical

### Requirement: Layer Style preview bounds its recomposite

A Layer Style preview update SHALL recomposite only the union of the layer paint
bounds before and after the change, clipped to the canvas, rather than the whole
document. A pixel, smart-object, type, or fill layer's paint bounds SHALL be its
rect unioned with its effect reach. A group's paint bounds SHALL be the union of
its descendants' paint bounds. An adjustment layer's paint bounds SHALL be the
document canvas, or its mask bounds when the mask is bounded. A missing path
SHALL have no paint bounds.

#### Scenario: A slider tick recomposites the paint bounds union

- **WHEN** a Layer Style value changes an effect size, distance, spread, opacity,
  colour, or visibility, or a group's or adjustment layer's blending value
- **THEN** the damaged rectangle is the union of the before and after paint
  bounds and is smaller than the document when those bounds are smaller

#### Scenario: A non-pixel style change does nothing

- **WHEN** a requested style value is refused or leaves the document unchanged
- **THEN** no recomposite is requested

### Requirement: Caches are bounded, purgeable, and reported

The renderer SHALL keep cached sources and passes in one process-wide cache with
a default 256 MiB byte budget, evicting least-recently-used entries when the
budget is exceeded, SHALL build an artifact larger than the budget but not store
it, SHALL expose an entry point that purges the cache, and SHALL report cache
hits, misses, resident bytes, and effect decodes through the metrics counters.
The application SHALL set the budget from the Memory Usage preference to one
eighth of the memory ceiling, clamped to 64 MiB–1 GiB (256 MiB when the host
reports no ceiling), and lowering the budget SHALL evict down to it at once.

#### Scenario: The budget evicts

- **WHEN** cached artifacts exceed the configured byte budget
- **THEN** older entries are evicted and later requests rebuild them correctly

#### Scenario: Purge forces rebuilds

- **WHEN** the cache is purged
- **THEN** the next composite misses and produces the same pixels as before

#### Scenario: Counters are visible

- **WHEN** the metrics report is read after composites
- **THEN** it includes source-cache hits, misses, resident bytes, and effect
  decodes

#### Scenario: The budget follows Memory Usage [lsc_budget_memory]

- **WHEN** the memory ceiling is 4 GiB, 64 GiB, 256 MiB, or unknown
- **THEN** the render cache budget is 512 MiB, 1 GiB, 64 MiB, or 256 MiB, and
  lowering the source-cache budget evicts resident entries down to it

### Requirement: The cache demonstrates a measurable speedup

An ignored benchmark SHALL measure a 4000×4000 document containing a
smart-filtered layer, a text layer with a drop shadow, and a canvas-sized styled
layer, comparing a 512×120 region composite (short enough to use the region path,
not banding) and repeated full composites against a purged baseline, and
comparing a dab-sized region composite on the canvas-sized styled layer with a
full composite.

#### Scenario: A warm region composite is at least ten times faster

- **WHEN** the benchmark runs a 512×120 region composite near the smart-filtered
  and styled layers with a warm cache
- **THEN** it is at least ten times faster than the same composite with a purged
  cache, and repeated full composites report cache hits

#### Scenario: A canvas-sized styled present beats a full composite

- **WHEN** a dab-sized region composite on a canvas-sized styled layer is timed
  against a full composite
- **THEN** the region composite is at least ten times faster and equals the full
  composite's slice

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

### Requirement: A build never waits on itself

A cache lookup SHALL NOT wait on a build that its own thread owns. A lookup that
re-enters the key it is building on the same thread, for example through a
payload whose digest collides with an enclosing one, SHALL build its own copy.
The first artifact published SHALL be the one every caller returns. Embedded
source keys SHALL include the object's nesting depth.

#### Scenario: A build re-entering its own key finishes [lsc_self_reentry]

- **WHEN** a lookup outside the worker pool builds a key and, inside that build,
  looks up the same key
- **THEN** both lookups return without waiting

### Requirement: Composited raster sources are cached

The renderer SHALL cache the exact straight-alpha RGBA buffer the CPU composites
for a proxy-less type layer, a smart-filtered smart object, and a channel-less
smart-object source, so the GPU can upload the same pixels instead of
reconstructing them. For a smart-filtered smart object with an enabled filter
mask, the cached buffer SHALL include the per-pixel mix between the filtered
chain output and the unfiltered base that the CPU applies. For a channel-less
smart object, the cached buffer SHALL be the embedded source scaled into the
layer rect. The cached buffer MUST be byte-identical to the uncached
per-composite render, and the cache key SHALL cover every input that can change
its pixels: the type model and rect, the smart-object payload and filter chain,
the filter mask, the font registry and missing-glyph setting, and the document
size.

#### Scenario: A smart-filter mask mix is cached exactly

- **WHEN** a smart-filtered smart object has an enabled filter mask and is
  composited twice
- **THEN** the second composite reuses the mixed buffer and the pixels equal a
  purge-then-composite

#### Scenario: A placed smart source is cached exactly

- **WHEN** a channel-less smart object is composited twice
- **THEN** the second composite reuses the placed buffer and the pixels equal a
  purge-then-composite

#### Scenario: A proxy-less type raster is cached exactly

- **WHEN** a proxy-less type layer is composited twice
- **THEN** the second composite reuses the raster and the pixels equal a
  purge-then-composite

#### Scenario: A filter-mask edit invalidates the buffer

- **WHEN** the smart-filter mask or its enabled flag changes and the document is
  composited again
- **THEN** the buffer is rebuilt and the pixels equal a purge-then-composite

#### Scenario: A payload or text edit invalidates the buffer

- **WHEN** the embedded payload, the type model, or the layer rect changes and
  the document is composited again
- **THEN** the buffer is rebuilt and the pixels equal a purge-then-composite

### Requirement: Warm bevel regions avoid effect-build cost

An ignored CPU profile SHALL measure a fixed, generated beveled-layer document
after a full composite warms its retained passes. The acceptance run SHALL use
one rendering worker and no concurrent tests in its process. It SHALL compare
the sum of two adjacent 128-row non-banded CPU composites with a single
256-row banded CPU composite covering exactly their union, at the same width.
After three untimed warm-up rounds, it SHALL measure nine rounds, alternating
which workload runs first, and assert that the median summed short-region time
divided by the median banded time is at most 4.0. The profile SHALL report both
medians, the ratio, a cold 128-row timing, and a warm full-composite timing.
Output equality checks SHALL occur outside the timed intervals and SHALL
compare both workloads byte for byte with the corresponding full-composite
slice.

The warm short-region path SHALL build no effect passes; deterministic unit
tests SHALL verify that directly, counting transient as well as cached builds.
The integration profile SHALL separately assert the fixture's expected cached
pass reuse through observable cache-hit deltas, zero warm source-cache misses,
and zero effect decodes. Generic source-cache metrics alone SHALL NOT be
reported as direct effect-build counters. The timing bound SHALL be asserted
only in the explicitly invoked ignored profile, not ordinary CI tests.

#### Scenario: A warm bevel profile isolates replay [rep_profile]

- **WHEN** the ignored profile is explicitly run on the generated bevel fixture
- **THEN** its single-worker median pair-to-union timing ratio is at most 4.0,
  it reports cold and warm timings, asserts the fixture's expected cache reuse
  signals, and verifies both workloads against the full-composite slice

### Requirement: A stack-mode change invalidates the cached source

Changing a smart object's active stack mode SHALL rebuild its embedded source
and the composited raster derived from it. The rebuilt pixels SHALL equal a
purge-then-composite. The embedded-source cache key SHALL include the active
mode, and the composited raster cache key SHALL include it as well.

#### Scenario: Switching the mode rebuilds the source [lsc_stack_invalidates]
- **WHEN** an object's stack mode changes from Median to Maximum and the document is composited again
- **THEN** the source is rebuilt from the payload and equals a purge-then-composite

#### Scenario: The composited raster is reused until the mode changes [lsc_stack_raster]
- **WHEN** an object with an active mode is composited twice, then its mode changes and it is composited again
- **THEN** the first two composites reuse the raster and the third rebuilds it
