## MODIFIED Requirements

### Requirement: Pattern Stamp tool

The Pattern Stamp SHALL paint the chosen built-in pattern through the source
stroke and record exactly one "Pattern Stamp" history state per stroke that
changed pixels. With Aligned on (the default) the tile SHALL be pinned to the
document origin; with it off, to the point where each stroke starts. The
options bar SHALL offer Size, Hardness, Mode, Opacity, Flow, a pattern picker
listing the built-in patterns with swatches, Aligned, and Impressionist
(off by default). Impressionist SHALL persist and apply deterministic diffuse
variation to built-in and preset tile lookups relative to the selected origin.

#### Scenario: An aligned stroke paints the document-pinned tile

- **WHEN** the `pattern_stamp_tool` self-test strokes the Checkerboard across x = 32 on white
- **THEN** one "Pattern Stamp" state is recorded, light grey (215) left of x = 32 and dark grey (90) right of it

#### Scenario: Unaligned pins the tile to the stroke

- **WHEN** an unaligned click at (20, 50) paints the Checkerboard
- **THEN** the pixel there is the tile's corner colour (215), where the document-aligned tile is dark

#### Scenario: Impressionist varies the tile [stamp_jitter]

- **WHEN** the same textured tile is painted with Impressionist off and on
- **THEN** the enabled result differs reproducibly and the option survives a settings round trip
