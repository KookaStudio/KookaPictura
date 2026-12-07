# tools/live-path-mirror Specification

## Purpose
The live path mirror, a Kooka Pictura extension: the Pen, Freeform Pen, and
shape tools mirror what they draw about a vertical or horizontal axis, so a
symmetric path or shape lands in one gesture.

## Requirements

### Requirement: Mirror axis option

The Pen tool group and the shape tools SHALL each offer a Mirror control on
their options bar with the choices Off, Vertical, and Horizontal. One axis
SHALL be active at a time. The axis position SHALL be stored as a fraction of
the document's width (Vertical) or height (Horizontal), SHALL default to the
centre, and SHALL persist with the tool options. Mirror SHALL default to Off.
This is a Kooka Pictura extension; no Photoshop version mirrors a path while
it is drawn.

#### Scenario: Mirror starts off and centred [mirror_default]

- **WHEN** the Pen and shape options are created with their defaults
- **THEN** Mirror is Off and the axis position is 0.5

#### Scenario: Mirror options persist [mirror_persist]

- **WHEN** Mirror is set to Horizontal at position 0.25 on the Pen bar and the tool options are saved and loaded
- **THEN** the Pen bar reads Horizontal at 0.25

### Requirement: Axis on the canvas

While a Pen-group drawing tool or a shape tool is active with Mirror on, the
canvas SHALL draw the axis across the document with a grip at each end, on the
document's edge. A press within 8 screen pixels of a grip SHALL drag the axis
instead of drawing, and SHALL add no history state. A press elsewhere, near
the axis or not, SHALL draw.

#### Scenario: The axis is drawn at the centre [axis_drawn]

- **WHEN** the Pen is active with Mirror Vertical on a 200×100 document
- **THEN** the canvas overlay's mirror axis is the line x = 100 from top to bottom of the document

#### Scenario: Dragging the axis moves it [axis_drag]

- **WHEN** the Pen is active with Mirror Vertical and the axis's top grip is dragged from (100, 0) to (50, 0) on a 200 px wide document
- **THEN** the mirror position is 0.25, the Work Path is unchanged, and the history has no new state

### Requirement: Live Pen mirror

With Mirror on, while the Pen or Freeform Pen draws, the canvas SHALL preview
the reflection of the subpath being drawn, including the rubber band and the
freeform or magnetic trail. A new Pen anchor placed within 8 screen pixels of
the axis SHALL snap onto it. When the subpath ends, the mirror SHALL be added
in the same history step as the end. A closed subpath SHALL gain a mirrored
closed subpath. An open subpath whose first and last anchors lie on the axis
SHALL become one closed subpath. An open subpath with one end on the axis
SHALL be joined to its mirror at that end. Any other open subpath SHALL gain
a mirrored open subpath. Ending an open subpath with no state of its own (a
tool switch in Path mode) SHALL record a "Mirror Path" state. A subpath resumed from an existing endpoint SHALL NOT be
mirrored.

#### Scenario: The drawn subpath is previewed mirrored [pen_preview]

- **WHEN** Mirror Vertical is on and two Pen anchors are placed left of the axis
- **THEN** the overlay preview contains the reflected segment on the right of the axis and the Work Path holds only the two drawn anchors

#### Scenario: An anchor near the axis snaps onto it [pen_snap]

- **WHEN** Mirror Vertical at x = 100 is on and a Pen anchor is placed at x = 103 at 100 % zoom
- **THEN** the anchor lies at x = 100

#### Scenario: A half outline closes on the axis [pen_join_closed]

- **WHEN** an open subpath from (100, 10) through (60, 50) to (100, 90) ends with Mirror Vertical at x = 100
- **THEN** the Work Path holds one closed subpath of four anchors, symmetric about x = 100

#### Scenario: One end on the axis joins an open path [pen_join_open]

- **WHEN** an open subpath from (100, 10) to (60, 50) ends with Mirror Vertical at x = 100
- **THEN** the Work Path holds one open subpath (140, 50), (100, 10), (60, 50)

#### Scenario: A path off the axis gains a mirrored copy [pen_copy]

- **WHEN** a closed triangle left of the axis is closed with Mirror Vertical on
- **THEN** the Work Path holds two closed subpaths, the second the reflection of the first, and one Undo removes the close and the mirror together

#### Scenario: Curve handles are mirrored [pen_handles]

- **WHEN** a subpath with smooth anchors is mirrored about a horizontal axis
- **THEN** every mirrored anchor and handle is the reflection of its source, and the copy runs in the same direction as the original

#### Scenario: A freeform stroke is mirrored [freeform_mirror]

- **WHEN** a Freeform Pen stroke is drawn left of a vertical axis with Mirror on
- **THEN** the Work Path holds the stroke and its reflection after one "Freeform Pen" state

#### Scenario: A tool switch records Mirror Path [pen_finish_state]

- **WHEN** an open subpath off the axis is ended by switching tools in Path mode with Mirror on
- **THEN** the history's newest state is "Mirror Path", and undoing it leaves the drawn subpath alone

#### Scenario: A resumed subpath is not mirrored again [pen_resume]

- **WHEN** an open subpath is resumed from its endpoint with Mirror on and ended
- **THEN** the Work Path gains no mirrored subpath

#### Scenario: Mirror off draws normally [pen_off]

- **WHEN** Mirror is Off and an open subpath is drawn and ended
- **THEN** the Work Path holds exactly the drawn subpath and the overlay shows no axis

### Requirement: Live shape mirror

With Mirror on, a shape tool's drag preview and its landed result SHALL include
the reflected outline: in the same shape layer (sharing its fill and stroke),
in the same Work Path, or in the same pixel fill, as one history state. A shape
whose outline overlaps its reflection SHALL be united with it. A mirrored shape
layer SHALL carry no live-shape properties. Mirror Off SHALL land the shape
unchanged.

#### Scenario: A rectangle lands with its mirror in one layer [shape_layer]

- **WHEN** a rectangle from (10, 10) to (40, 40) is drawn in Shape mode with Mirror Vertical at x = 100
- **THEN** one new shape layer holds two subpaths, the second spanning x 160–190, and the layer has no live-shape properties

#### Scenario: The drag preview shows the mirror [shape_preview]

- **WHEN** a rectangle drag is in progress with Mirror Vertical on
- **THEN** the overlay preview covers both the drawn rectangle and its reflection

#### Scenario: An overlapping shape is united [shape_union]

- **WHEN** an ellipse crossing the axis is drawn in Shape mode with Mirror Vertical on
- **THEN** the shape layer's coverage at a point inside the overlap is filled

#### Scenario: Pixels mode fills both halves [shape_pixels]

- **WHEN** a rectangle is drawn in Pixels mode with Mirror Horizontal on
- **THEN** the active layer is painted inside the rectangle and inside its reflection

#### Scenario: Mirror off lands a single shape [shape_off]

- **WHEN** a rectangle is drawn in Shape mode with Mirror Off
- **THEN** the new shape layer holds one subpath and keeps its live-shape properties
