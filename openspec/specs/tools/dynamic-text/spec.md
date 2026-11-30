# tools/dynamic-text Specification

## Purpose
CC Dynamic Text on shapes and paths: the Circle, Arch, Bow, and On Path shapes
a type layer can take, the automatic size that fills the shape, the position
and direction controls, how the type follows geometry changes, and how it
saves and reopens.

## Requirements

### Requirement: The options-bar Dynamic Text menu sets a type layer's shape

The four type tools' options bars SHALL carry a Dynamic Text menu button
listing None, Circle, Arch, Bow, On Path, and Block, enabled exactly when the
current layer is a type layer. Choosing Circle, Arch, or Bow SHALL turn the
layer into on-path type on a generated path of that shape, centred on the layer
and as wide as it (centred on and as wide as the current path when the layer is
already path type, so switching shapes never grows the frame). On
Path SHALL be enabled only for on-path type and SHALL keep its path. Block
SHALL be enabled only for horizontal type and is specified by
`tools/dynamic-text-block`. Each change SHALL record one "Dynamic Text" history
state and keep the text editable; undo SHALL restore the previous layer.

#### Scenario: Circle turns point type into dynamic circle type [dt_apply_circle]

- **WHEN** `tst_dynamic_text::optionsMenuAppliesCircle` commits point type,
  makes it current, and chooses Circle from the options-bar menu
- **THEN** one "Dynamic Text" state is added, the layer is on-path type on a
  closed path with Dynamic Text Circle, and undo restores the point type

#### Scenario: On Path needs a path and keeps it [dt_on_path]

- **WHEN** `tst_dynamic_text::onPathKeepsPath` checks the menu for a point type
  layer, then for on-path type on a Work Path, and chooses On Path
- **THEN** On Path is disabled for the point type; for the path type it is
  enabled, the layer becomes dynamic, and its path points are unchanged

#### Scenario: The preset paths [dt_preset_paths]

- **WHEN** `pictura-render::dynamic_preset_paths` builds Circle, Arch, and Bow
  in a 200 px frame
- **THEN** Circle is closed with diameter 200 and starts at its leftmost point;
  Arch is an open semicircle 200 wide and 100 tall, rising from its ends; and
  Bow is open, 200 wide, and about 33 px tall

#### Scenario: Switching shapes keeps the frame [dt_switch_frame]

- **WHEN** `pictura-render::dynamic_switching_keeps_the_frame` turns point type
  into Circle, then cycles None, Circle, Arch, None, Bow, and Circle
- **THEN** every path is as wide as the first Circle

### Requirement: Dynamic type is sized to fill its shape

While a layer is dynamic, its type size SHALL be computed so that the text
fills the available path length, from the start marker to the end marker
(by default a closed path's circumference, or the length from the start to the
end of an open path), without overflow, clamped to 1–1296.
The size SHALL be recomputed whenever the text, character attributes, shape,
position, direction, markers, or geometry change. The Character panel's size field
SHALL be disabled for a dynamic layer.

#### Scenario: The fitted text fills the path [dt_fit]

- **WHEN** `pictura-render::dynamic_fit_fills_path` lays out a short word and
  then a long sentence dynamically on the same open path
- **THEN** in both, the text's advance is within 1% of the path length with no
  overflow, and the long sentence has the smaller size

#### Scenario: Typing refits the size [dt_fit_typing]

- **WHEN** `tst_dynamic_text::typingRefitsSize` reopens a dynamic Arch layer
  with the Type tool, types more text, and commits
- **THEN** the layer stays dynamic Arch and its stored size is smaller than
  before

#### Scenario: The Character panel locks the size [dt_size_locked]

- **WHEN** `tst_dynamic_text::characterSizeDisabled` makes a dynamic layer
  current, then plain point type
- **THEN** the Character panel's size field is disabled for the dynamic layer
  and enabled for the point type

#### Scenario: The fit spans the markers [dt_fit_markers]

- **WHEN** `pictura-render::dynamic_fit_spans_markers` fits the same text on
  an open path with no end marker and with start 50 and end 150 on a 300 px
  path
- **THEN** the second text's advance is within 1% of 100 px and its size is
  about a third of the first's

### Requirement: Position and direction place the text on the path

Position SHALL set the text against the path: Above (the baseline on the path,
outside a clockwise circle), Center (the type's vertical centre on the path),
or Below (the type's ascent on the path). Reverse Direction SHALL lay the text
along the path in the opposite direction, flipping it to the other side.

#### Scenario: Center and Below move the text across the path [dt_position]

- **WHEN** `pictura-render::dynamic_position_offsets` lays the same text Above,
  Center, and Below a horizontal path
- **THEN** Center's glyph pens sit (ascent − descent) / 2 below Above's, and
  Below's sit one ascent below Above's

#### Scenario: Reverse runs the text the other way [dt_reverse]

- **WHEN** `pictura-render::dynamic_reverse_flips_direction` lays text on a
  left-to-right path with and without Reverse Direction
- **THEN** the reversed glyphs advance right to left and are rotated by half a
  turn

### Requirement: The Properties panel edits Dynamic Text

The Properties panel SHALL show a Dynamic Text section for a type layer, and
hide it for other layers, with Shape (None, Circle, Arch, Bow, On Path,
Block), Position (Above Path, Center, Below Path), and Reverse Direction
reflecting the layer. Position and Reverse Direction SHALL be enabled only for
Circle, Arch, Bow, and On Path. Each edit SHALL record one "Dynamic Text"
state.

#### Scenario: The section edits shape, position, and direction [dt_properties]

- **WHEN** `tst_dynamic_text::propertiesSectionEdits` makes a type layer
  current, sets Shape to Circle, Position to Below Path, and checks Reverse
  Direction
- **THEN** the section is visible, each edit adds one "Dynamic Text" state, and
  the layer reports Circle, Below, and reversed

#### Scenario: The section is hidden for non-type layers [dt_properties_hidden]

- **WHEN** `tst_dynamic_text::propertiesSectionEdits` makes a pixel layer
  current
- **THEN** the Dynamic Text section is hidden

### Requirement: Dynamic type reflows when its geometry changes

Free Transform of a dynamic layer SHALL transform its path, and the size SHALL
be refitted to the transformed path rather than scaled with the transform.
Switching between Circle, Arch, and Bow SHALL regenerate the path in the
current path's bounding box. The layer SHALL stay dynamic and editable.

#### Scenario: A non-uniform transform refits the size [dt_transform]

- **WHEN** `pictura-render::dynamic_transform_refits` scales a dynamic Arch
  layer by 2× horizontally and 1× vertically
- **THEN** the layer stays dynamic Arch, its path is twice as wide, and its
  size is the fit for the new path length, not the √2 scale

#### Scenario: Free Transform in the app keeps the layer dynamic [dt_transform_app]

- **WHEN** `tst_dynamic_text::transformRefits` stretches a dynamic Circle
  layer's right edge out by half its width with Free Transform
- **THEN** the layer stays dynamic Circle, its path grows, and its size grows

### Requirement: None turns Dynamic Text off

Choosing None SHALL leave the layer as plain on-path type on the same path,
at the last fitted size, with no Dynamic Text settings.

#### Scenario: None keeps the path and the size [dt_none]

- **WHEN** `tst_dynamic_text::noneKeepsPath` makes a Bow layer and then chooses
  None
- **THEN** the layer is on-path type with the same path points and size, and it
  reports no Dynamic Text shape

### Requirement: A Type click on the selected shape layer's path starts path type

A Type tool click on the path of the selected shape layer (its vector mask)
SHALL start path type on that path, as a click on the Work Path or a saved path
does. The new type layer SHALL own a copy of the path and SHALL not be linked
to the shape layer.

#### Scenario: Clicking a shape's edge starts on-path type [dt_shape_click]

- **WHEN** `tst_dynamic_text::shapeLayerClickStartsPathType` draws an ellipse
  shape layer with no Work Path, keeps it selected, clicks its edge with
  Horizontal Type, types, and commits
- **THEN** the new layer is on-path type on a closed path, and the shape layer
  is unchanged

### Requirement: Dynamic type saves and reopens

A dynamic layer SHALL write its path to `Txt2` `TextFrameSet` as on-path type
at the fitted size, so other readers see plain type on a path. It SHALL also
write a private `picturaDynamicText` object (shape, position, reverse) in the
`TySh` text descriptor. Reopening the file in Pictura SHALL restore the
Dynamic Text settings, and a closed on-path frame SHALL reopen closed. Photoshop
CC's own Dynamic Text encoding is not read or written.

#### Scenario: Dynamic settings survive save and open [dt_psd_roundtrip]

- **WHEN** `pictura-render::dynamic_survives_save_and_open` adds a dynamic
  Circle layer (Below, reversed), writes the PSD, and reads it back
- **THEN** `type_layer_spec` reports the same shape, position, direction, closed
  path, and fitted size

#### Scenario: The private descriptor is written and read [dt_psd_descriptor]

- **WHEN** `pictura-codec::dynamic_text_descriptor_round_trips` authors a Bow,
  Center, reversed spec and a plain on-path spec, and decodes both text
  descriptors
- **THEN** the first decodes as Bow, Center, and reversed, and the second
  carries no `picturaDynamicText` and decodes as none

#### Scenario: A closed on-path frame reopens closed [dt_psd_closed]

- **WHEN** `pictura-codec::closed_on_path_frame_reopens_closed` writes on-path
  type on a closed four-anchor path and reads it back
- **THEN** the path is closed with four anchors
