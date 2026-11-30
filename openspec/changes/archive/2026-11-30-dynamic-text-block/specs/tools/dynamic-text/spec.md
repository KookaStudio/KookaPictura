## MODIFIED Requirements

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
