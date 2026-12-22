# compositing/banded-compositing Specification

## Purpose
Composites a per-pixel layer stack in horizontal bands so large documents stay
within memory and cache budgets.

## Requirements

### Requirement: Per-pixel stacks composite in bands

The CPU compositor SHALL composite a region taller than two bands of a stack
whose every layer can be sampled per region, including cached smart-object
sources, smart-filter outputs, type rasters, and cached effect passes, a band of
rows at a time, the bands in parallel, writing each band straight into the
output planes, so it never holds the region's whole floating-point canvas. The
result SHALL be byte-identical to compositing the region on one canvas, and the
canvas-to-buffer conversion SHALL fill its planes in parallel.

#### Scenario: Bands equal one canvas [bc_exact]

- **WHEN** a stack with offset and partial layers, Dissolve and other blend
  modes, a raster mask, an isolated group with a clipped child, and an
  adjustment layer is composited whole and over a sub-region
- **THEN** both are byte-identical to the single-canvas composite

#### Scenario: A short type layer renders in its bands [bc_type]

- **WHEN** the same stack carries a type layer without a rasterized proxy
- **THEN** the banded composite is byte-identical to the single-canvas one

#### Scenario: Cached object layers stay in bands [bc_objects]

- **WHEN** a tall document with a smart-filtered layer, a proxy-less type layer,
  and a styled layer is composited banded and whole
- **THEN** the two outputs are byte-identical

### Requirement: Sub-region banded composites build bounded effect passes

A banded composite whose clip is a sub-region of the document SHALL build each
visible layer's effect pass bounded to that clip and MUST NOT build a
whole-document effect pass for that sub-region. A whole-document banded composite
MAY use the cached whole-layer effect pass. The resulting pixels MUST remain
byte-identical to compositing the same region on one canvas.

#### Scenario: A banded sub-region builds one bounded effect pass [bc_effect_region]

- **WHEN** a styled document is composited in bands over a sub-region that is
  smaller than the document
- **THEN** each styled layer builds one effect pass bounded to the sub-region,
  no whole-layer pass is built, and the result equals the single-canvas crop
