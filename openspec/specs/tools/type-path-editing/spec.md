# tools/type-path-editing Specification

## Purpose
Editing a committed type layer's own path (CS6): the Paths panel Type Path
row, Path and Direct Selection anchor, handle, and whole-path edits, on-path
type's start and end markers and flipping across the path, Dynamic Text
refitting on each edit, and how the edits save and reopen.

## Requirements

### Requirement: The Paths panel lists the selected layer's Type Path

While the selected layer is on-path or area type, the Paths panel SHALL list a
`<layer> Type Path` row whose thumbnail is that layer's path. Selecting the
row SHALL make the type path the target of Path Selection and Direct
Selection. The row SHALL offer Make Selection, Fill Path, and Stroke Path, and
SHALL NOT offer Save, Duplicate, Rename, or Delete. Point and paragraph type
SHALL list no Type Path row.

#### Scenario: The Type Path row follows the selected layer [tpe_panel_row]

- **WHEN** `tst_type_path_edit::pathsPanelListsTypePath` commits on-path type,
  selects the layer, then selects a point type layer
- **THEN** the panel lists `<name> Type Path` for the on-path layer, and no
  Type Path row for the point type layer

### Requirement: Path and Direct Selection edit a type layer's path

With the selected layer on-path or area type, Path Selection and Direct
Selection SHALL show and edit that layer's path on the canvas. A Direct
Selection drag of an anchor or a handle, and a Path Selection drag of the
whole path, SHALL move the path and re-lay the type along it (area type
reflowing inside it) while dragging. On release each drag SHALL record one
history state, labelled "Drag Anchor Point", "Drag Direction Point", or "Drag
Path". Undo SHALL restore the layer's path and pixels. The Pen, the shape
tools, and path operations SHALL NOT edit a type path.

#### Scenario: Dragging an anchor re-lays on-path type [tpe_anchor_drag]

- **WHEN** `tst_type_path_edit::directSelectionDragsAnchor` commits on-path
  type on an open two-anchor Work Path, deletes the Work Path, and drags the
  last anchor down with Direct Selection
- **THEN** one "Drag Anchor Point" state is added, the layer's path end moved
  by the drag, the layer's pixels changed, and undo restores the first path

#### Scenario: Dragging a handle reshapes the path [tpe_handle_drag]

- **WHEN** `tst_type_path_edit::directSelectionDragsHandle` drags an anchor's
  out handle of an on-path type layer
- **THEN** one "Drag Direction Point" state is added and that handle moved

#### Scenario: Path Selection moves the whole path [tpe_path_drag]

- **WHEN** `tst_type_path_edit::pathSelectionMovesPath` drags an on-path type
  layer's path 30 px right with Path Selection
- **THEN** one "Drag Path" state is added and every anchor moved 30 px right

#### Scenario: Area type reflows when its path changes [tpe_area_reflow]

- **WHEN** `pictura-render::type_path_edit_reflows_area` narrows an area type
  layer's closed path to half its width
- **THEN** the text breaks into more lines and the layer rect is narrower

#### Scenario: The Pen does not reach a type path [tpe_pen_ignores]

- **WHEN** `tst_type_path_edit::penIgnoresTypePath` selects an on-path type
  layer and clicks twice with the Pen
- **THEN** the clicks draw a Work Path and the type layer's path is unchanged

### Requirement: A type path keeps its form

A type path SHALL stay one component with at least two anchors, and area
type's path SHALL stay closed. An edit that would add or remove a component,
leave fewer than two anchors, or open an area path SHALL be refused, leaving
the layer unchanged with no history state.

#### Scenario: Malformed edits are refused [tpe_form]

- **WHEN** `pictura-render::type_path_edit_keeps_its_form` edits on-path type
  to two components, to one anchor, and to no components, and edits area type
  to an open path
- **THEN** each edit is refused, and an edit to one open three-anchor
  component on the on-path type is accepted

### Requirement: Dynamic Text refits on every path edit

A path edit to dynamic type SHALL refit its size to the edited path. Editing
the path of a Circle, Arch, or Bow layer SHALL turn its shape into On Path,
keeping its position and direction.

#### Scenario: Stretching a dynamic path grows the size [tpe_dynamic_refit]

- **WHEN** `pictura-render::type_path_edit_refits_dynamic` moves the end anchor
  of a dynamic Arch layer so the path is longer
- **THEN** the layer is dynamic On Path with the same position and direction,
  and its size is the fit for the longer path

#### Scenario: A canvas edit refits in the app [tpe_dynamic_app]

- **WHEN** `tst_type_path_edit::dynamicAnchorDragRefits` applies Circle to a
  type layer, then drags one of its anchors outward with Direct Selection
- **THEN** one "Drag Anchor Point" state is added, the layer reports Dynamic
  Text On Path, and its stored size grew

### Requirement: The start and end markers place on-path type

On-path type SHALL carry a start marker and an end marker on its path. The
text SHALL run from the start marker towards the end marker and overflow past
the end marker. By default the end marker is at the end of an open path, and
one loop after the start on a closed one. While Path Selection or Direct
Selection targets the path, both markers SHALL be drawn, and a drag starting
on a marker SHALL slide it along the path. The start marker SHALL stay before
the end marker on an open path. On release each drag SHALL record one "Edit
Type Layer" history state.

#### Scenario: The end marker limits the text [tpe_end_limit]

- **WHEN** `pictura-render::path_layout_honours_end_marker` lays the same text
  on an open path with no end marker and with the end marker at half the path
- **THEN** the first fits with no overflow; the second stops its glyphs before
  the half-way point and reports overflow at the marker

#### Scenario: Dragging the start marker moves the text [tpe_start_drag]

- **WHEN** `tst_type_path_edit::dragStartMarker` drags an on-path layer's start
  marker 40 px along its horizontal path with Path Selection
- **THEN** one "Edit Type Layer" state is added, the stored start grew by about
  40 px, and the layer's left edge moved right

#### Scenario: Dragging the end marker shortens the run [tpe_end_drag]

- **WHEN** `tst_type_path_edit::dragEndMarker` drags the end marker of an
  on-path layer back to the middle of its path with Direct Selection
- **THEN** one "Edit Type Layer" state is added and the layer reports an end
  marker at about half the path length

#### Scenario: Marker positions are reported along the path [tpe_markers]

- **WHEN** `pictura-render::type_path_markers_sit_on_the_path` asks for the
  markers of on-path type with start 20 and no end, then moves the start
  marker towards a point beyond the end marker
- **THEN** the start marker is 20 px along the path and the end marker at its
  end, and the moved start stops at the end marker

### Requirement: Dragging a marker across the path flips the type

Dragging the start or end marker to the other side of the path SHALL flip the
type: the glyphs move to the other side and read in the opposite direction,
and the markers keep their canvas points while swapping roles. Flipping
dynamic type SHALL toggle its Reverse Direction. Flipping again SHALL restore
the original side and direction.

#### Scenario: Flip reverses and swaps the markers [tpe_flip_engine]

- **WHEN** `pictura-render::flip_reverses_and_swaps_markers` lays text on a
  left-to-right path with start 10 and end 150, flips it, and flips it again
- **THEN** the flipped glyphs advance right to left on the other side with
  their start at the old end point; flipping again restores the first layout

#### Scenario: Dragging across the path flips in the app [tpe_flip_drag]

- **WHEN** `tst_type_path_edit::dragAcrossFlips` drags the start marker of
  plain on-path type and of a dynamic Arch layer across the path
- **THEN** each drag records one "Edit Type Layer" state; the plain layer
  reports flipped, and the dynamic layer reports Reverse Direction

### Requirement: Edited type paths save and reopen

An edited type path SHALL be written as the layer's `Txt2` path. The end
marker SHALL be written as the second `TextRange` fraction and the flip as
path-data key `7`, and Pictura SHALL read both back.

#### Scenario: End and flip survive the text-engine data [tpe_codec_roundtrip]

- **WHEN** `pictura-codec::type_path_end_and_flip_round_trip` writes on-path
  type with start 20, end 120, and flip set, and plain on-path type, and
  reads both back
- **THEN** the first restores start, end, and flip within half a pixel; the
  second has no end and no flip

#### Scenario: An edited path survives save and open [tpe_psd_roundtrip]

- **WHEN** `pictura-render::edited_type_path_survives_save_and_open` edits a
  dynamic Bow layer's anchor, flips it, sets its end marker, writes the PSD,
  and reads it back
- **THEN** `type_layer_spec` reports the edited anchors, Dynamic Text On Path
  with Reverse Direction, the end marker, and the fitted size

#### Scenario: Save and reopen in the app [tpe_app_roundtrip]

- **WHEN** `tst_type_path_edit::editSaveReopen` drags an anchor of on-path
  type, saves the document as PSD, and reopens it
- **THEN** the reopened layer's path has the dragged anchor
