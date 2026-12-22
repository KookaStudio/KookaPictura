# compositing/effect-pass-blocks Specification

## Purpose
Retains the effect passes of a layer too large for one cached whole-layer
pass in document blocks, so revisited regions and edits away from a block
reuse its passes while producing exactly the whole-layer pixels.

## Requirements

### Requirement: Large layers retain effect passes in blocks

When a layer's whole-layer effect passes would exceed a quarter of the
layer-source budget, the renderer SHALL build and retain its passes per
document block instead of as one whole-layer artifact, and SHALL serve a
region or whole-canvas composite from the blocks it meets. The composite MUST
be byte-identical to the composite with whole-layer passes, and a block that
is resident MUST NOT be rebuilt.

#### Scenario: Block passes equal whole passes [epb_exact]

- **WHEN** a document whose styled layers carry shadow, glows, overlays, satin,
  stroke and bevel (one with Blend Interior Effects, one with a mask hiding
  effects, one not covering the canvas) is composited with blocks forced, over
  regions crossing block borders and over the whole canvas
- **THEN** every output is byte-identical to the composite with whole-layer
  passes

#### Scenario: Overlays without transparency shapes cover the canvas [epb_unshaped]

- **WHEN** a styled layer with Transparency Shapes Layer off and colour and
  gradient overlays, covering part of the canvas, is composited with blocks
  forced, over a region outside its rectangle, a region around it, and the
  whole canvas
- **THEN** every output is byte-identical to the composite with whole-layer
  passes, including the overlays outside the layer's rectangle

#### Scenario: Resident blocks are reused [epb_reuse]

- **WHEN** a region is composited twice, and then an overlapping region is
  composited
- **THEN** the second composite builds no block, and the overlapping one builds
  only the blocks the first did not cover

#### Scenario: A small request builds only its part [epb_part]

- **WHEN** a request covers less than a quarter of a block that is not
  resident, as a brush frame's dab does, and later a request covers the block
- **THEN** the small request builds transient passes over its part only and
  retains nothing, the larger request builds and retains the block, and a
  small request inside the resident block then builds nothing

#### Scenario: Small layers keep the whole-layer pass [epb_small]

- **WHEN** a styled layer whose passes fit the budget share is composited
- **THEN** one whole-layer pass is retained and no block is built

### Requirement: An edit invalidates only the blocks it can reach

A block's cache key SHALL cover a tiled pixel layer's planes only within the
block grown by the effects' change reach, so an edit to the layer's pixels
SHALL rebuild only the blocks whose grown rectangle meets the edited tiles.
A feathered raster mask's plane SHALL be covered within that rectangle grown
further by the feather's reach. A layer whose planes are not tiled, or whose
content is not plain pixels, SHALL key every block on its whole content.

#### Scenario: Painting rebuilds nearby blocks only [epb_paint_local]

- **WHEN** one tile of a large styled layer's pixels is edited and a region
  spanning near and far blocks is composited again
- **THEN** only the blocks whose grown rectangle meets the edited tile are
  rebuilt, and the output equals the whole-layer composite of the edited
  document

#### Scenario: A feathered mask edit rebuilds blocks in the feather's reach [epb_feather]

- **WHEN** one tile of a feathered raster mask on a large styled layer is
  edited, the feather reaching a block the effects alone do not
- **THEN** exactly the blocks whose rectangle grown by the effects' and the
  feather's reach meets the tile are rebuilt, and the output equals the
  whole-layer composite of the edited document

#### Scenario: Untiled content keys every block [epb_whole_key]

- **WHEN** a flat (untiled) styled layer served from blocks is edited
- **THEN** every block it meets is rebuilt and the output equals the
  whole-layer composite

#### Scenario: Zoom and paint on a large styled layer stay responsive [epb_feel]

- **WHEN** a 13583×5417 RGB document whose full-canvas layer carries eight or
  more effects is zoomed in and out, panned back over visited areas, and
  painted on in the windowed app
- **THEN** visited areas redraw without rebuilding their effects, and strokes
  refresh only the blocks near them

### Requirement: Pass blocks keep to their share of the cache

Pass blocks SHALL hold at most half the layer-source budget: retaining a
block SHALL evict the least recently used blocks first, and SHALL NOT evict
another kind's entry while older blocks remain. One request SHALL retain no
more blocks than that share holds by their worst-case size, building the rest
as transient passes over its part.

#### Scenario: Blocks do not evict other entries [epb_share]

- **WHEN** a text raster is cached and then more pass blocks than half the
  budget holds are retained
- **THEN** the text raster stays resident, the blocks hold at most half the
  budget, and the oldest block is the one evicted

#### Scenario: A request larger than the share keeps what fits [epb_request_cap]

- **WHEN** a whole-canvas composite meets four blocks of a styled layer whose
  share holds two, and the composite is repeated twice
- **THEN** the first composite builds every block, and each repeat rebuilds
  the same two blocks while the first two stay resident

### Requirement: A GPU region replays block passes per slot

For a region composite on the GPU, where every pass is a region-wide
dispatch, the renderer SHALL merge the `i`-th pass of each group of every
block into one pass over the region, so the dispatch count is that of one
block, not of every block. Each pixel MUST meet the same passes in the same
order with the same values as in the unmerged blocks. When blocks disagree on
a slot's blend mode the passes SHALL be replayed unmerged and the GPU memory
estimate SHALL count every pass.

#### Scenario: Merged slots keep every pixel's passes [epb_gpu_merge]

- **WHEN** a region crossing four blocks of a styled layer is merged
- **THEN** the merged passes number at most a quarter of the blocks' passes,
  stay within the region, and every pixel meets the same mode, alpha and
  8-bit colour, in order, as in the blocks' passes

### Requirement: A gradient stroke generates only what it samples

A gradient stroke's region or block build SHALL generate its gradient only
over the part of the layer's (aligned) or document's (unaligned) gradient
geometry that its output samples, clamped to that geometry's edges, and the
samples MUST equal the whole build's.

#### Scenario: A region build generates only its gradient [epb_gradient]

- **WHEN** a gradient stroke, aligned and unaligned, is built over a region
  crossing a large layer's corner
- **THEN** it generates no more gradient samples than the region holds, and
  every sample equals the whole build's
