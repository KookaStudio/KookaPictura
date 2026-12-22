# compositing/uniform-tile-shortcuts Specification

## Purpose
Skipping the composite where the tile states already tell the answer: a band
copies its opaque base in the tile columns where every layer above is
transparent, and a reduced display tile fills the blocks the display source
shows as one value, so a sparse large document's fit-zoom tiles avoid the
full-resolution composite, byte for byte.

## Requirements

### Requirement: Bare tile columns of a band copy the opaque base

When a band's first composited root is a plain opaque layer of an 8-bit RGB
document and every root shown above it is a plain pixel layer, the band SHALL
copy the base's colour at alpha 255 in each tile column where every shown
layer above it is transparent, read from its alpha tiles without scanning
them, and SHALL composite only the other columns. The band SHALL equal the
band composited whole, byte for byte. A stack the path does not accept, or a
document with no layers, SHALL leave the band to the canvas.

#### Scenario: A sparse stack composites as its short bands do [utc_sparse]

- **WHEN** strokes on a layer over an opaque Background are composited as one band
- **THEN** the result equals the same region composited band by band

#### Scenario: Bare columns follow the transparent tiles [utc_columns]

- **WHEN** a band is cut for layers whose alpha is uniformly 0 in some tile columns
- **THEN** exactly those columns are bare, and adjacent runs alike merge

#### Scenario: A bare column skips the canvas [utc_skip]

- **WHEN** a band has a bare tile column
- **THEN** that column holds the base's colour at alpha 255 and the rest equals the composited band

#### Scenario: A dense or open stack leaves the band to the canvas [utc_refuse]

- **WHEN** a layer above is dense everywhere, or the base is not opaque
- **THEN** the path writes nothing and the band is composited as before

#### Scenario: A document without layers leaves the band to the canvas [utc_empty]

- **WHEN** a band of a document with no layers is offered to the path
- **THEN** it declines without writing or panicking

### Requirement: A reduced tile fills solid blocks without reading level 0

A tile above level 0 of the composite display source SHALL fill each block of
whole tile columns (at least `2^level` wide) whose every level-0 pixel the
source would give one value, as told from tile states alone, with that value
premultiplied, and SHALL NOT composite, premultiply, or halve that block. The
tile SHALL equal the same tile built from the level-0 source, byte for byte.
The value SHALL be the one the display source shows: the stored composite's
uniform tiles when the display reads the stored composite, otherwise a
uniform opaque base under shown layers transparent there, converted to the
display as the source converts it.

#### Scenario: A solid block is the base colour under transparent layers [utc_probe]

- **WHEN** a block lies over a uniform opaque Background with only transparent layer tiles above it
- **THEN** the probe answers the Background's colour at alpha 255, equal to the composited block, and it answers nothing over a stroke, a dense Background, or a non-RGB document

#### Scenario: A level with solid blocks equals the reduced composite [utc_level]

- **WHEN** levels 1 to 4 of a document are reduced with the probe, over whole, inset and overhanging rectangles
- **THEN** each equals the level reduced without it, and the probe answered blocks only where the Background is uniform

#### Scenario: A solid block reads as the display shows it [utc_display]

- **WHEN** the app's probe is asked over a stored composite and over layers
- **THEN** it answers the displayed colour over uniform blocks and nothing over a painted patch

#### Scenario: Reduced tiles from solid blocks match the display source [utc_tiles]

- **WHEN** every reduced tile of a stored-composite and of a layered document is built with the probe
- **THEN** each equals the tile built from the display source alone

#### Scenario: The fit-zoom tile job is faster on a sparse large document [utc_profile]

- **WHEN** the 21000² jump-back profile runs before and after on the same host
- **THEN** the fit-zoom tile job time is recorded against the issue's 2615 ms

### Requirement: A styled document declines the layer-backed solid probe

The layer-backed solid-block probe SHALL decline a document that has a visible
or hidden layer carrying a layer style, so building the probe MUST NOT build
whole-document effect passes. The stored-composite probe and unstyled layered
probes MUST keep their existing solid-block answers. Declining the probe MUST
leave tile pixels unchanged.

#### Scenario: A styled document declines the layer probe [utc_styled_probe]

- **WHEN** `CompositeSolid::new` is asked for a document with a styled layer
- **THEN** it returns `None` without building effect passes, while an unstyled
  or stored-composite document still answers its solid blocks
