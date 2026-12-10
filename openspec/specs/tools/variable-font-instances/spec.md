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

### Requirement: An installed font replaces its stand-in face

Registering a family and style that is already registered SHALL keep the
registered face. Replacing it SHALL keep the face when the bytes are the same,
and otherwise SHALL replace the face under that family, style and PostScript
name and SHALL invalidate cached type, so a font installed after a stand-in was
registered under its name takes over.

#### Scenario: New bytes replace a registered face [vf_replace]

- **WHEN** a family is registered as Regular with one font, registered again with a bold font, then replaced with the bold font twice
- **THEN** the second registration keeps the first face; after the first replacement its PostScript name is the bold font's and the registry generation has advanced, and the second replacement keeps the same face

### Requirement: A non-default instance is not embedded as PDF live text

Photoshop PDF export SHALL NOT embed a variable font's instance away from its
default coordinates as live text, since the embedded file draws at its default
coordinates; such a type layer SHALL stay in the page image.

#### Scenario: Only the default instance embeds [vf_pdf_raster]

- **WHEN** the generated variable font is registered as Regular and as Bold
- **THEN** the Regular face can be embedded in a PDF and the Bold face cannot

### Requirement: A named instance carries its own PostScript name

A face registered at a named instance SHALL report that instance's
PostScript name. That name is the `fvar` instance's PostScript name ID when
the font gives one. Otherwise it is the default face's PostScript prefix
followed by `-` and the style without spaces. Type layers SHALL store this
name, and a font name lookup by it SHALL resolve to the instance.

#### Scenario: The instance's PostScript name resolves back to it [vf_postscript]

- **WHEN** the generated variable font (whose default PostScript name is `GenVar-Regular`) is registered as "Bold"
- **THEN** its PostScript name is `GenVar-Bold`, and `GenVar-Bold` resolves to the Bold face's family
