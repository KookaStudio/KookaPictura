# interop/svg-import Specification

## Purpose
Defines how the application opens SVG files: which content becomes editable shape layers and groups, which content is rasterized, and what is skipped, reported, or refused.

## Requirements

### Requirement: SVG files open through the normal file workflow

The application SHALL recognize an SVG by its content or by the `.svg` suffix in File > Open, file drops, and the command line, and SHALL import it on the open worker. The imported document SHALL be an 8-bit sRGB document whose canvas is the SVG's resolved pixel size rounded up. It SHALL be untitled, so Save does not write over the source file, and the source SHALL be added to the recent files.

#### Scenario: An SVG opens as an untitled layered document [svg_open]

- **WHEN** an SVG file is opened with File > Open
- **THEN** a document of the SVG's pixel size opens with its shapes as layers, has no file path, and the SVG is the most recent file

#### Scenario: Content identifies an SVG [svg_sniff]

- **WHEN** the leading bytes hold an `<svg` root after a byte-order mark, XML declaration, comment, or doctype
- **THEN** the file is recognized as SVG, and an HTML page or a raster file is not

#### Scenario: A long header does not hide an SVG [svg_long_header]

- **WHEN** an SVG without a suffix has a 5,000-byte comment before its root and is opened, or opened with Open As
- **THEN** it imports as layers

### Requirement: Paths and basic shapes become shape layers

Paths, rectangles, circles, ellipses, lines, polylines, and polygons with a solid fill SHALL become shape layers with the element's geometry, transforms, fill rule, and colour. Fill opacity SHALL become the layer's Fill. An `id` SHALL become the layer name. A linear gradient with opaque stops and pad spread, and a circular radial gradient centred on the canvas, SHALL become a gradient fill.

#### Scenario: Representative paths and colours import [svg_paths_colours]

- **WHEN** an SVG holds a rectangle, a circle, and a curved path with hexadecimal, named, and CSS colours
- **THEN** each is a shape layer in document order with that colour, and the composite matches a render of the SVG within the antialiasing tolerance

#### Scenario: Fill rules are kept [svg_fill_rule]

- **WHEN** two nested outlines are filled with `evenodd` and with `nonzero`
- **THEN** the inner area is empty for the first and filled for the second

#### Scenario: A loop of one curve is kept [svg_loop]

- **WHEN** a closed subpath is one curve that returns to its start, alone or beside another subpath
- **THEN** it is part of the shape layer and the composite matches a render of the SVG

#### Scenario: Gradients stay editable [svg_gradient]

- **WHEN** a shape has a linear gradient whose midpoint is away from the canvas centre
- **THEN** it is a shape layer with a linear gradient fill that matches a render of the SVG

### Requirement: Strokes stay vector

A solid, opaque, undashed, mitred stroke of an even whole-pixel width up to 250 on a closed axis-aligned outline SHALL become a centred Stroke effect when the whole stroke lies inside the canvas and every edge of the outline bounds the filled area. Any other solid or gradient stroke SHALL become a separate shape layer holding the stroke's outline, in paint order.

#### Scenario: Strokes import as an effect or an outline [svg_stroke]

- **WHEN** an SVG holds a rectangle with a 4-pixel stroke and an open curve with a round-capped dashed stroke
- **THEN** the rectangle has a centred 4-pixel Stroke effect, the curve is a shape layer of its stroke outline, and the composite matches a render of the SVG

#### Scenario: The effect is used only where it matches [svg_stroke_limits]

- **WHEN** a stroked outline reaches the canvas edge, crosses or touches itself, or has an edge inside the filled area
- **THEN** its stroke is an outline shape layer and the composite matches a render of the SVG

### Requirement: Groups become layer groups

A `<g>` SHALL become a layer group carrying its opacity and blend mode, Pass Through when it has neither. A single simple clip path SHALL become the group's vector mask. An unnamed group that
holds one layer SHALL fold its opacity and blend mode into that layer.

#### Scenario: Groups keep opacity, blending, and clipping [svg_groups]

- **WHEN** an SVG holds a named group with opacity 0.5 and `mix-blend-mode: multiply`, and a group with a circular clip path
- **THEN** the first is a Multiply layer group at 50% and the second has a vector mask

### Requirement: Other content is rasterized alone

Text, embedded raster images, pattern fills, masked or filtered groups, and any paint the shape model cannot hold SHALL be rendered at document resolution into a pixel layer cropped to the element, leaving its siblings as shape layers. The layer SHALL keep the element's `id` as its name, and hidden text SHALL make no layer. Text whose font is not installed SHALL be drawn with an installed font.

#### Scenario: Only the inexpressible element is rasterized [svg_raster_fallback]

- **WHEN** an SVG holds a plain rectangle, a pattern-filled rectangle, and a blurred group with a transform
- **THEN** the first is a shape layer, the others are pixel layers at their place, and the composite matches a render of the SVG

#### Scenario: A rasterized element keeps its name [svg_raster_name]

- **WHEN** a rectangle with an `id` is filtered or masked
- **THEN** its pixel layer has that name

#### Scenario: Hidden text is left out [svg_hidden_text]

- **WHEN** a text has `visibility="hidden"`
- **THEN** no layer is made for it

#### Scenario: Text without its font is still drawn [svg_text_font]

- **WHEN** a text names no font or one that is not installed
- **THEN** it is drawn with an installed font, or a warning says it was skipped when there is none

### Requirement: Unsupported constructs are skipped and reported

The importer SHALL skip scripts, animation, embedded HTML, linked images, external style sheets, and external references, SHALL never read another file or make a network request, and SHALL show one warning that lists what was skipped. A supported file SHALL open without a warning.

#### Scenario: Skipped constructs are listed once [svg_unsupported_warning]

- **WHEN** an SVG with a shape, two scripts, an animation, and an image linked to an existing local file is opened
- **THEN** the shape opens, the linked image's pixels do not appear, and one warning names each kind once

#### Scenario: Embedded SVG images are included [svg_embedded_warning]

- **WHEN** an SVG image embedded in the file holds a script and a linked image
- **THEN** the warning names both kinds

### Requirement: Unsafe or malformed files are refused

The importer SHALL refuse malformed XML, a root other than `<svg>`, a canvas or fallback raster over the image budget, and a file over its size, node, or nesting limits. A refusal SHALL report the file and reason and SHALL add no document.

#### Scenario: Malformed and oversized files are refused [svg_refused]

- **WHEN** a truncated SVG, an SVG declaring a 1,000,000-pixel canvas, or one nested past the limit is opened
- **THEN** the open fails with a message and no document is added

### Requirement: Import and export agree

The importer SHALL leave SVG export unchanged, and SHALL read the application's own exported vector shapes back as shape layers and its exported pixel layers back as pixel layers.

#### Scenario: An exported document round-trips [svg_round_trip]

- **WHEN** a document with solid and gradient shape layers in a group, or with a pixel layer, is exported to SVG and opened again
- **THEN** the shapes are shape layers in a group, the pixel layer is a pixel layer, and the composite matches the original within the antialiasing tolerance
