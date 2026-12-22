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
A layer whose planes are not tiled, or whose content is not plain pixels,
SHALL key every block on its whole content.

#### Scenario: Painting rebuilds nearby blocks only [epb_paint_local]

- **WHEN** one tile of a large styled layer's pixels is edited and a region
  spanning near and far blocks is composited again
- **THEN** only the blocks whose grown rectangle meets the edited tile are
  rebuilt, and the output equals the whole-layer composite of the edited
  document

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
