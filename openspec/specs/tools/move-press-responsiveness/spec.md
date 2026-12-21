# tools/move-press-responsiveness Specification

## Purpose
Keeps switching to the Move tool free and a Move press sized by the view, not the document, so dragging a layer that covers a large canvas starts without a stall.

## Requirements

### Requirement: Switching to the Move tool builds no preview

Activating the Move tool, including the tool policy an undo or a transform reset
re-applies, SHALL NOT build the Move drag preview. The first press SHALL build it.

#### Scenario: Activation and undo build nothing [mvp_no_activation_bake]

- **WHEN** the Move tool is activated on a movable layer, and then an edit is undone
- **THEN** no preview image exists after either, and the next press builds one

### Requirement: A large layer previews from the view

When the Move tool presses on a move group (one layer, several selected layers,
or a link set) whose every member is a pixel layer or a shape layer, none being
type, a smart object, a group, or adjustment content, whose content is larger
than 4 MP, and the canvas presents a pyramid level, the press SHALL build the
preview at that level from what the canvas shows. A member MAY carry a layer
mask, a vector mask, or layer effects. The content SHALL be the union of the
members' reach: a shape's or a styled layer's reach (its outline or pixel box
with its effect reach and its clipped run), else its pixel content. The backdrop
SHALL cover only the content clipped to the presented rect, with every member
hidden, and the moving image SHALL cover only the content within a quarter of
the presented rect beyond each edge. One member's moving image SHALL be the
layer alone, with the preview applying its opacity; several members' moving
image SHALL be the members composited together over transparency, each with its
own opacity and blend, at opacity 255. A shape's or styled layer's moving image
SHALL be a reduced composite of it alone, and its layer-effect sizes MUST be
scaled by the preview level so a stroke keeps its document width. At level 0 the
backdrop MUST equal the document composited with the members hidden. The
marching ants SHALL box the whole content.

#### Scenario: The preview follows the view, not the document [mvp_view_preview]

- **WHEN** a canvas-sized layer over a background is pressed while the canvas
  presents level 2 over part of the document, at level 0, and with the layer off
  screen
- **THEN** the backdrop is the background over the on-screen part at that level,
  the moving image covers the layer within a quarter view at that level, a layer
  off screen has neither, and a Move drag commits the dragged offset

#### Scenario: A large shape previews from the view [mvp_shape_view]

- **WHEN** a shape layer whose reach is larger than 4 MP over a background is
  pressed while the canvas presents level 2 over part of the document
- **THEN** the backdrop is the background with the shape hidden at that level,
  the moving image is the shape over its reach at that level, the marching ants
  box the reach, and a Move drag commits the dragged offset

#### Scenario: A stroked shape's effect follows the level [mvp_shape_stroke]

- **WHEN** a shape layer with a 20 px layer-effect stroke and a reach larger than
  4 MP is pressed while the canvas presents level 2
- **THEN** the moving image is built at level 2 and its stroke is about a quarter
  of its document width

#### Scenario: A move group previews from the view [mvp_group_view]

- **WHEN** two large half-opaque layers over a background are pressed together
  while the canvas presents level 2 over part of the document, and the Move tool
  drags a two-layer link set at 1/8 zoom in the app
- **THEN** the backdrop is the background with both hidden, the moving image is
  both layers composited together at that level with their opacity baked in and
  a preview opacity of 255, the content is their union, and the drag commits the
  offset to both

#### Scenario: A styled layer previews from the view [mvp_effects_view]

- **WHEN** a large pixel layer with a layer-effect stroke over a background is
  pressed while the canvas presents level 2
- **THEN** a view preview is built at level 2, its content is the layer's effect
  reach, the backdrop hides the layer, and the stroke is scaled to the level

### Requirement: Other moves keep the full-resolution preview

The press SHALL keep the full-resolution preview for a move group with a type,
smart-object, group, or adjustment member, content of at most 4 MP, and a canvas
presenting no level or an empty rect.

#### Scenario: Exceptions keep the exact preview [mvp_exact_fallback]

- **WHEN** a view preview is asked for with no presented level, an empty rect, a
  1 MP layer, or a group that holds a type layer
- **THEN** none is built

### Requirement: Only a scale-free document reduces faithfully

A document SHALL count as reducing faithfully only when no visible layer, at any
depth, has layer effects, live type, a smart-object source or smart filters, fill
content, or an undecoded vector fill. A hidden layer MUST NOT disqualify a
reduction, because it draws nothing. A shape layer's moving image is reduced
separately: its solid fill and vector mask are scale-free, and its layer-effect
sizes SHALL be scaled by the preview level.

#### Scenario: Effects and nested type disqualify [mvp_faithful]

- **WHEN** a plain document, the same document with an effects block, one with
  live type inside a group, and one whose styled layer is hidden are checked
- **THEN** only the plain document and the document with the hidden styled layer
  reduce faithfully

### Requirement: A drag past the margin rebuilds the moving image

While dragging a view preview, when the content on screen leaves the region the
moving image covers, the moving image SHALL be rebuilt around the shifted view at
the same level, for every member of the move group. A shape's coverage SHALL use
its reach, not its canvas-sized layer rect. A drag that stays inside the region
MUST NOT rebuild it.

#### Scenario: Leaving the region rebuilds [mvp_follow]

- **WHEN** a view preview is dragged within its margin, and then half a view further
- **THEN** the first drag rebuilds nothing and the second rebuilds an image whose
  region covers the layer now on screen

#### Scenario: A shape follows its reach [mvp_shape_follow]

- **WHEN** a shape view preview is dragged within its margin, and then far enough
  to carry the shape's reach past the margin
- **THEN** the first drag rebuilds nothing and the second rebuilds an image around
  the shifted view

#### Scenario: A move group follows as one [mvp_group_follow]

- **WHEN** a two-layer view preview is dragged half a view past its margin
- **THEN** the rebuilt image composites both layers over the new region

#### Scenario: A large document stays responsive [mvp_large_manual]

- **WHEN** on a real display, a 16507×16196 document with a canvas-sized layer is
  switched to the Move tool and the layer is dragged at fit zoom and at 100 %
- **THEN** the switch shows no stall, the press starts the drag without a visible
  stall, and the dragged layer shows its pixels at each zoom

### Requirement: A type layer's Move is sized by its ink

When the Move tool presses on a type layer, the preview and the commit SHALL be
sized by the layer's ink plus its enabled effect pad, not its paragraph box or
the canvas. A type layer with no raster channels SHALL be materialized once on
the press, so the ink can be measured and later presses reuse the raster. A
clipped member, whose base is stationary, is also sized by its own ink. A
knockout, a clipped run above a base, or a vector mask MAY keep the conservative
reach because the layer's appearance then depends on more than its raster. An
empty or disabled effects block MUST NOT make the reach the canvas.

#### Scenario: A large paragraph box moves by its ink [mvp_type_ink]
- **WHEN** a paragraph type layer whose box is large but not near the canvas is moved
- **THEN** the moving image and the damage cover the ink, not the box

#### Scenario: An effect adds only its pad [mvp_type_effects]
- **WHEN** a type layer carrying an enabled drop shadow is moved
- **THEN** the reach is the ink plus the shadow pad and is smaller than the paragraph box

#### Scenario: A channel-less type layer materializes [mvp_type_source]
- **WHEN** a type layer with no raster channels is pressed with the Move tool
- **THEN** the press renders its raster once and the move crop is the ink

#### Scenario: A clipped type layer moves by its own ink [mvp_type_clipped]
- **WHEN** a type layer clipped to a stationary base is moved
- **THEN** the move crop is the type's ink, not the base's reach

### Requirement: A small move group composites only its union

A move group whose content is at most 4 MP SHALL render its full-resolution
moving image by compositing the members over their union rect clamped to the
canvas, not the whole document.

#### Scenario: A small group's image is its union [mvp_small_group]

- **WHEN** two small layers in a large document are rendered as a move group
- **THEN** the image covers their union clamped to the canvas and shows both
  layers at their places

### Requirement: A Move press on the CPU stays within 50 ms

With GPU compute off, on a 4000×4000 RGB document with canvas-sized layers whose
visible layers reduce faithfully, a Move press on one plain layer or a move group
at fit and at 100 %, on a styled layer at fit and at 100 %, and on a plain layer
at fit in a document holding a small styled layer elsewhere, SHALL build its
preview within 50 ms on the reference machine, and a release SHALL return to the
event loop within 50 ms. A press at a reduced level whose unfaithful layer's
reach is the whole canvas (#1933) and any composite of a canvas-sized styled
layer (#1932) MAY exceed it.

#### Scenario: Press and release are timed on the CPU [mvp_cpu_budget]

- **WHEN** `move_gesture_profile` runs at `PICTURA_PROFILE_SIDE=4000` in a release
  build, and on a real display a 4000×4000 document is dragged with GPU compute
  off
- **THEN** the one-layer, group, styled-at-fit, styled-at-100% and small
  styled-elsewhere-at-fit presses and the release report 50 ms or less, and
  those drags start and end without a visible stall

### Requirement: A backdrop a reduction would misdraw is reduced from baked rasters

Above level 0, when the backdrop (the document with every member hidden) or the
above-layer patch holds a visible layer a reduced copy would not draw
faithfully, the view preview SHALL still be built by rendering each visible
unfaithful leaf layer once at full resolution over its own reach and reducing a
copy of the document with that plain raster in its place. The result is
approximate where an effect or blend reads the layers below and at antialiased
edges. A visible group that itself carries effects SHALL fall back to compositing
the patch at full resolution and reducing it as the display pyramid reduces the
composite, so the fallback equals the pyramid's pixels for that patch. An
unfaithful leaf layer with no bounded reach paints nothing and SHALL be replaced
by an empty layer.

#### Scenario: A styled layer elsewhere reduces from a baked raster [mvp_unfaithful_backdrop]

- **WHEN** a large plain layer is pressed at level 2 in a document that also
  holds a small styled layer elsewhere below it
- **THEN** a view preview is built, and its backdrop is the reduction of the
  document with the styled layer replaced by its full-resolution raster over its
  reach, which differs from the exact display pyramid at its partial-alpha edges

#### Scenario: An unbounded unfaithful layer keeps the exact backdrop [mvp_unfaithful_fallback]

- **WHEN** a large plain layer is pressed at level 2 in a document that also
  holds a visible group carrying effects below it
- **THEN** a view preview is built, and its backdrop equals the display pyramid
  of the document with the moving layer hidden over the same patch
