# tools/dynamic-text-block Specification

## Purpose
CC Dynamic Text Block: horizontal paragraph type whose lines are each sized
to span the text box, the stack fitted to the box, with Word Gap and Line Gap
in place of word spacing and leading; how it follows edits, box changes, and
Free Transform, and how it saves and reopens.

## Requirements

### Requirement: Block turns a type layer into box type that fills its box

Choosing Block from the Dynamic Text menu SHALL turn a horizontal type layer
into Block type in a box: paragraph type SHALL keep its box, and point, path,
and area type SHALL take their layer rect as the box, dropping the path. Block
SHALL be refused for vertical type. Each change SHALL record one "Dynamic
Text" history state and keep the text editable; undo SHALL restore the
previous layer.

#### Scenario: Block turns point type into Block type [dtb_apply_menu]

- **WHEN** `tst_dynamic_text::optionsMenuAppliesBlock` commits point type, makes
  it current, and chooses Block from the options-bar menu
- **THEN** one "Dynamic Text" state is added, the layer is paragraph type
  reporting Block, the Character panel's size field is disabled, and undo
  restores the point type

#### Scenario: Applying Block takes the layer rect as the box [dtb_apply_box]

- **WHEN** `pictura-render::block_apply_takes_the_layer_rect` applies Block to
  point type, to on-path type, and to paragraph type, and to vertical type
- **THEN** point and path type become paragraph type boxed on their previous
  layer rect with no path; paragraph type keeps its box; vertical type is
  refused

### Requirement: Block lines span the box and the stack fits it

A Block layer SHALL break its words into lines (keeping hard line breaks) and
size each line so that it spans the box width, shrinking the whole stack
uniformly when it would be taller than the box. Of the candidate breaks, the
one whose shrunk stack covers the most of the box SHALL be used. Sizes SHALL
be clamped to 1–1296, and Block text SHALL never overflow its box.

#### Scenario: Every line spans the same width and the stack fits [dtb_fill]

- **WHEN** `pictura-render::block_lines_fill_the_box` lays out a six-word
  sentence in a square box
- **THEN** every line's width is within 1% of the same width, no wider than the
  box; the stack is no taller than the box; the width or the stack height is
  within 1% of the box's; and lines with different words have different sizes

#### Scenario: Hard line breaks start new lines [dtb_hard_breaks]

- **WHEN** `pictura-render::block_keeps_hard_breaks` lays out two one-word
  paragraphs in a wide box
- **THEN** there are exactly two lines, one per paragraph

#### Scenario: Resizing the box refits [dtb_resize]

- **WHEN** `pictura-render::block_box_resize_refits` lays out the same text in a
  box, the box scaled 2× both ways, and a box half as wide and twice as tall
- **THEN** the 2× box has the same breaks at twice every size, and the narrow
  box has more lines

#### Scenario: Editing the text refits [dtb_edit]

- **WHEN** `pictura-render::block_text_edit_refits` lays out a short text and
  the same text with more words in one box
- **THEN** the longer text's smallest line size is smaller

#### Scenario: Typing in the app refits a Block layer [dtb_edit_app]

- **WHEN** `tst_dynamic_text::blockTypingRefits` reopens a Block layer with the
  Type tool, types more words, and commits
- **THEN** the layer still reports Block and its stored size is smaller

### Requirement: Word Gap and Line Gap space the Block layout

Word Gap SHALL set the space between words on a line, and Line Gap the space
above each line after the first, each in percent of that line's size, 0–100,
with defaults 25 and 0. They replace the word space and the leading.

#### Scenario: The gaps space words and lines [dtb_gaps]

- **WHEN** `pictura-render::block_gaps_space_words_and_lines` lays out a
  two-word line with Word Gap 50 and two paragraphs with Line Gap 20
- **THEN** the second word starts 50% of the line size after the first word's
  advance, and the second line's top sits 20% of its size below the first
  line's descent

### Requirement: The Properties panel edits Block's gaps

The Properties panel's Dynamic Text section SHALL show Word Gap and Line Gap
fields, enabled exactly when Shape is Block; Position and Reverse Direction
SHALL be disabled for Block. Each edit SHALL record one "Dynamic Text" state.

#### Scenario: The section sets Block and its gaps [dtb_properties]

- **WHEN** `tst_dynamic_text::blockPropertiesGaps` makes a type layer current,
  sets Shape to Block, then Word Gap to 60 and Line Gap to 10
- **THEN** each edit adds one "Dynamic Text" state; the gap fields are enabled
  and Position and Reverse Direction disabled; the layer reports Block with
  gaps 60 and 10

### Requirement: Block follows Free Transform and shape changes

Free Transform of a Block layer without rotation or skew SHALL resize its box
and refit the sizes, keeping an identity matrix; a rotating or skewing
transform SHALL transform it as paragraph type. None SHALL leave paragraph type
in the same box at the stored size with no Block settings, and Circle, Arch, or
Bow SHALL build the preset across the box.

#### Scenario: A stretch resizes the box [dtb_transform]

- **WHEN** `pictura-render::block_transform_resizes_box` scales a Block layer
  2× horizontally and 1× vertically
- **THEN** the layer stays Block with an identity matrix and a box twice as
  wide

#### Scenario: Free Transform in the app refits [dtb_transform_app]

- **WHEN** `tst_dynamic_text::blockTransformRefits` drags a Block layer's
  bottom-right Free Transform handle out by half its width and height
- **THEN** the layer stays Block, its box grows, and its stored size grows

#### Scenario: None and Circle leave Block [dtb_leave]

- **WHEN** `pictura-render::block_none_and_presets` turns a Block layer None,
  and turns it into Circle
- **THEN** None leaves paragraph type with the same box and size and no Block;
  Circle leaves on-path type as wide as the box, with no Block

### Requirement: Block caret and outlines follow the Block layout

The caret SHALL have one stop per UTF-16 boundary, placed on the Block layout,
and Convert to Shape and Create Work Path SHALL outline the Block layout.

#### Scenario: Caret stops and outline follow the lines [dtb_caret_outline]

- **WHEN** `pictura-render::block_caret_and_outline` lays out two paragraphs as
  Block and asks for caret stops and outline paths
- **THEN** there is one stop per UTF-16 boundary, the second paragraph's stops
  sit below the first's, and the outline spans the stack's height

### Requirement: Block type saves and reopens

A Block layer SHALL write paragraph type in its box at its smallest line size,
so other readers see plain box type, plus the private `picturaDynamicText`
object with shape 5 and both gaps. Reopening in Pictura SHALL restore Block
and its gaps.

#### Scenario: Block survives save and open [dtb_psd_roundtrip]

- **WHEN** `pictura-render::block_survives_save_and_open` adds a Block layer
  with gaps 40 and 15, writes the PSD, and reads it back
- **THEN** `type_layer_spec` reports Block with gaps 40 and 15, the same box,
  and the same stored size

#### Scenario: The private descriptor carries Block [dtb_psd_descriptor]

- **WHEN** `pictura-codec::dynamic_block_descriptor_round_trips` authors a Block
  spec and decodes its text descriptor
- **THEN** `decode_dynamic_block` returns the gaps and `decode_dynamic_text`
  returns none
