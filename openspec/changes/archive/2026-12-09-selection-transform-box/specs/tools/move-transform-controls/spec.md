## MODIFIED Requirements

### Requirement: Transform controls box on the active layer

While the Move tool is active, `Show Transform Controls` is checked, and the
active layer is transformable, the application SHALL show the Free Transform
bounding box and its eight handles on that layer, without the reference-point
marker. With a selection active the box SHALL hug what a handle gesture
transforms, as CS6 draws it: the selected pixels the layer shows, which the
gesture lifts, or the layer's content when the selection reaches every pixel
the layer shows (the case in which the Move tool moves the whole layer). A
selection over none of the layer's shown pixels, or one active while a layer
mask is the edit target, SHALL show no box. When the active layer belongs to a link set
the box SHALL span the union of every transformable member's content rect, and a
handle gesture SHALL transform the whole set exactly as the linked Free
Transform session does. The box SHALL be rebuilt when the active layer changes,
when its content rect changes (including an undo), when the link set changes,
and when the document changes; it SHALL be hidden when the checkbox is
unchecked, the tool changes, or the layer is not
transformable (a Background, group, adjustment, or position-locked layer).
With a reaching selection, a handle gesture SHALL transform the whole layer
rather than lift the selected pixels. The box SHALL be rebuilt when the
selection changes. Showing the box MUST NOT record a history state, and MUST NOT start a transform
session or change the layer: the box is drawn round the layer's content, and a
session (which trims the layer to that box) SHALL begin only when a press grabs
one of its handles.

#### Scenario: Checking the box shows the controls [lmtc_box_shown]

- **WHEN** `Show Transform Controls` is checked with the Move tool on a raster layer
- **THEN** the canvas shows the box and handles round the layer's content, no reference-point marker is drawn, and no transform session runs

#### Scenario: Unchecking hides the box [lmtc_box_hidden]

- **WHEN** the checkbox is unchecked while the box is shown
- **THEN** the overlay ends and no transform session remains

#### Scenario: The box follows the active layer [lmtc_box_follows]

- **WHEN** another transformable layer is selected, or the layer's content changes, while the box is shown
- **THEN** the box is rebuilt on the new layer or the new content rect

#### Scenario: The box spans a link set [lmtc_box_linked]

- **WHEN** the active layer belongs to a link set
- **THEN** the box spans the union of the set's content rects and follows the set when it is linked or unlinked

#### Scenario: An untransformable target shows no box [lmtc_box_refused]

- **WHEN** the active layer is a Background, a group, an adjustment layer, or position-locked
- **THEN** no box is shown and no session begins

#### Scenario: A selection suppresses the box [lmtc_box_selection]

- **WHEN** a selection over none of the layer's shown pixels becomes active while the box is shown
- **THEN** the box is hidden until the selection is cleared

#### Scenario: A selection boxes the selected pixels [lmtc_box_selected]

- **WHEN** a selection over some of the layer's shown pixels becomes active while the box is shown
- **THEN** the box hugs those selected pixels (a hard selection round the whole content boxes the content) and returns to the layer's content when the selection is cleared

#### Scenario: A reaching selection keeps the layer's box [lmtc_box_reaching_selection]

- **WHEN** a feathered selection reaches every pixel the layer shows, covering some only in part, and a handle is dragged and applied
- **THEN** the box hugs the layer's content, and the whole layer transforms, leaving nothing of it outside the new box

#### Scenario: Showing the box records nothing [lmtc_box_no_history]

- **WHEN** the box is shown and hidden without a gesture
- **THEN** the history count is unchanged

#### Scenario: The idle box leaves the layer alone [lmtc_box_idle]

- **WHEN** `tst_transform_controls::idleBoxLeavesTheLayerAlone` shows the box on a canvas-sized layer holding a small square
- **THEN** the box hugs the square while the layer keeps its full rect, so a filter run with the box up can still spread past the square
