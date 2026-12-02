# compositing/fill-layer-region-cost Specification

## Purpose
The cost contract for compositing fill and adjustment layers: work bounded to the composited region, with byte-identical output across banded, region, and whole-canvas composites.

## Requirements

### Requirement: A gradient fill generates only the region it composites

When the CPU compositor composites a gradient fill layer into a band, tile, or
region, it SHALL generate gradient samples only for the pixels of that band,
tile, or region that lie inside the layer's content box, while the layer's
full rect still sets the gradient geometry. The banded, region, and
whole-canvas composites of a stack with a gradient, pattern, or solid fill, or
with a Levels or Curves layer, MUST stay byte-identical to each other.

#### Scenario: A region generates only its own samples [flrc_region_samples]

- **WHEN** a 64 × 64 region of a 300 × 260 document whose gradient fill covers
  the canvas is composited
- **THEN** exactly 64 × 64 gradient samples are generated

#### Scenario: Bands and regions equal the whole composite [flrc_exact]

- **WHEN** documents with a Multiply gradient fill, a pattern fill, a solid
  fill, a Levels layer, and a Curves layer over a textured background are each
  composited whole on one canvas, in bands, and over a tile, a full-width strip,
  and a full-height strip
- **THEN** every result equals the same pixels of the one-canvas composite

### Requirement: A gradient fill composites only its content box

A gradient fill layer SHALL blend only inside its content box (the layer's rect
confined by its mask, as a solid fill uses), and the gradient inside the box
SHALL be the same as the full rect's gradient at those pixels.

#### Scenario: A masked gradient fill leaves the backdrop outside its box [flrc_content_box]

- **WHEN** a canvas-sized gradient fill is given a mask that is opaque over an
  80 × 60 box and zero elsewhere
- **THEN** pixels inside the box equal the unmasked composite and pixels
  outside equal the backdrop
