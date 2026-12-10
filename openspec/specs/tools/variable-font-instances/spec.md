# tools/variable-font-instances Specification

## Purpose
Rendering a variable font's named instance at its `fvar` coordinates when the font is registered in that instance's style, with the instance's own PostScript name.

## Requirements

### Requirement: A variable font's named instance renders in its coordinates

When a face is registered for a family and style, and the font has an `fvar`
table, the engine SHALL look for a named instance whose subfamily name
matches the style. Case and spacing SHALL be ignored, and an empty style
SHALL match "Regular". On a match, the engine SHALL shape, measure, rasterize
and outline the face at that instance's axis coordinates. When no instance
matches, the face SHALL render at the font's default coordinates. Faces
registered from one font file SHALL share a single copy of its bytes.

#### Scenario: A bold instance draws heavier than the regular instance [vf_instance_render]

- **WHEN** a generated variable font with Regular and Bold named instances is registered under one family as "Regular" and as "Bold"
- **THEN** the same glyph rendered in the Bold face covers more pixels than in the Regular face, and its outline differs

#### Scenario: An unknown style keeps the default coordinates [vf_unknown_style]

- **WHEN** the generated variable font is registered as "Condensed"
- **THEN** its glyph renders the same as the Regular face

#### Scenario: Instances of one file share its bytes [vf_shared_bytes]

- **WHEN** the generated variable font is registered for two styles
- **THEN** both faces read the same byte buffer

### Requirement: A named instance carries its own PostScript name

A face registered at a named instance SHALL report that instance's
PostScript name. That name is the `fvar` instance's PostScript name ID when
the font gives one. Otherwise it is the default face's PostScript prefix
followed by `-` and the style without spaces. Type layers SHALL store this
name, and a font name lookup by it SHALL resolve to the instance.

#### Scenario: The instance's PostScript name resolves back to it [vf_postscript]

- **WHEN** the generated variable font (whose default PostScript name is `GenVar-Regular`) is registered as "Bold"
- **THEN** its PostScript name is `GenVar-Bold`, and `GenVar-Bold` resolves to the Bold face's family
