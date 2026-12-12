# tools/smart-guides Specification

## Purpose
Magenta alignment guides and magnetic snapping while the Move tool drags a
layer or the Type tool drags text, with a gap-distance readout.

## Requirements

### Requirement: Alignment guides while moving content

While the Move tool drags a layer, or the Type tool drags text, the canvas SHALL
draw magenta alignment guides and snap the moving content when one of its
content-box edges or centres (left, horizontal centre, right; top, vertical
centre, bottom) comes within eight screen pixels of the document's matching edge
or centre, or of another visible layer's matching content-box edge or centre.
Snapping SHALL apply the smallest offset that aligns the edge; when the document
and a layer are equally close, the layer alignment SHALL win. Every layer the
Move tool is moving — each selected layer and every member of its link set — and
their descendants SHALL NOT be used as references, so a multi-selection never
snaps to itself; groups and adjustment layers SHALL contribute no reference box.
The guides SHALL clear when the drag ends or when no alignment is active.

#### Scenario: Snap to the document centre [sg_document_centre]

- **WHEN** `tst_smart_guides::documentCentre` drags a layer's content centre to within eight screen pixels of the document centre
- **THEN** a magenta guide is drawn at the document centre and, on release, the layer's content centre equals the document centre

#### Scenario: Snap to another layer's edge [sg_layer_edge]

- **WHEN** `tst_smart_guides::layerEdge` drags one layer's left content edge to within eight screen pixels of another layer's left content edge
- **THEN** a magenta vertical guide is drawn at that x and, on release, the two left edges coincide

#### Scenario: No snap beyond the threshold [sg_threshold]

- **WHEN** `tst_smart_guides::threshold` drags the same edge just outside eight screen pixels of the target
- **THEN** no guide is drawn and the layer keeps the pointer's offset

#### Scenario: Guides clear on release [sg_clears]

- **WHEN** `tst_smart_guides::documentCentre` releases the drag
- **THEN** the canvas reports no smart guides

#### Scenario: The Type tool's text move snaps too [sg_type_move]

- **WHEN** `tst_smart_guides::typeMove` drags live text so its ink box centre approaches the document centre
- **THEN** the guide is drawn during the drag and the committed type layer's ink box is centred

#### Scenario: A multi-selection is not its own reference [sg_no_self]

- **WHEN** two linked layers are both selected and the Move tool drags them
- **THEN** neither moving layer appears among the smart-guide references

### Requirement: Gap distance readout

While a smart guide is active, the canvas SHALL show the distance between the
moving content box and the reference content box along the guide's axis, in the
rulers' unit, near the guide.

#### Scenario: The gap reads in the rulers' unit [sg_gap]

- **WHEN** `tst_smart_guides::gapReadout` aligns a layer to another layer that sits 36 px below it at 72 ppi with the rulers in inches
- **THEN** the guide's gap label reads `0.500 in`

### Requirement: Smart guide geometry

The smart-guide solver SHALL choose the smallest alignment offset per axis
within the threshold, prefer the earlier reference on ties, then the document,
and report every coincident guide line after snapping.

#### Scenario: Two coincident guides [sg_two_lines]

- **WHEN** `tst_smart_guides::twoLines` snaps a layer so its left edge meets a reference's left edge and its centre meets that reference's right edge
- **THEN** two vertical guide lines are reported at the two aligned positions

#### Scenario: A tie prefers the layer [sg_tie]

- **WHEN** `tst_smart_guides::tiePrefersLayer` places a moving edge equally close to a document target and a reference layer's target
- **THEN** the solver snaps to the reference layer's target, not the document's

### Requirement: Smart Guides visibility toggle

`View > Show > Smart Guides` SHALL be a checkable command, on by default, that
controls whether smart guides are active. It SHALL have no default shortcut;
`Shift+Ctrl+;` belongs to `View > Snap`, as in CS6. While `View > Snap` is off,
smart guides SHALL draw only where content is already exactly aligned and
SHALL NOT pull it (`ui/view-snap`). Turning it off
SHALL clear any active guides and SHALL stop Move and Type drags from snapping
or drawing guides; turning it on SHALL restore both. `View > Extras` off SHALL
also clear any active smart guides and SHALL stop drags from snapping or drawing
them without changing the Show checkmark; turning Extras on SHALL restore the
behavior selected by the Show toggle. The setting SHALL apply to every open
document and SHALL persist across restarts.

#### Scenario: The menu turns smart guides off and on [sg_toggle]

- **WHEN** `tst_smart_guides::smartGuidesToggle` triggers `View > Show > Smart Guides` off, drags a layer near the document centre, then triggers it on
- **THEN** no guide is drawn and the layer keeps the pointer offset while off; a guide is drawn and the layer snaps while on; and the session stores the choice

#### Scenario: The shortcut is bound [sg_shortcut]

- **WHEN** `tst_smart_guides::smartGuidesToggle` reads the command's default shortcut
- **THEN** it is empty, and `Shift+Ctrl+;` is bound to `View > Snap`

#### Scenario: Extras disables smart guides [sg_extras]

- **WHEN** Smart Guides is on, Extras is turned off, a Move drag passes near the document centre, and Extras is turned on
- **THEN** no guide is drawn and no snap occurs while Extras is off, the Show checkmark stays checked, and snapping returns with Extras on

### Requirement: The Type tool's text move snaps both type boxes

While the Type tool drags live text, the box round the rendered characters (the
ink box) and the dashed type box drawn round the text SHALL move together, and
each SHALL snap. A box snaps to Smart Guides when they are shown, and to the
View > Snap To targets while View > Snap is on. On each axis, a Smart Guide and
a Snap To target SHALL compete as they do for the Move tool. Between the two
boxes, the box needing the smaller adjustment SHALL win, and the ink box SHALL
win a tie. A dashed box with no area SHALL take no part. The edited layer
SHALL NOT be a target.

#### Scenario: Smart Guides snap the dashed box [sg_type_dashed_box]

- **WHEN** a paragraph type box much larger than its text is dragged with the Type tool, so that the dashed box's centre is two pixels short of the document centre and the ink box's centre is far from it
- **THEN** guides are drawn at the document centre and the dashed box's centre lands on the document centre

#### Scenario: A shown guide snaps the dashed box [snap_type_dashed_box]

- **WHEN** Smart Guides are hidden, a vertical guide is shown, and a paragraph type box is dragged with the Type tool so its dashed right edge is three pixels short of the guide
- **THEN** the dashed box's right edge lands on the guide

#### Scenario: A shown guide still snaps the ink box [snap_type_ink_box]

- **WHEN** Smart Guides are hidden, a vertical guide is shown, and a paragraph type box much wider than its text is dragged with the Type tool so the ink box's right edge is two pixels short of the guide and both dashed edges are out of reach
- **THEN** the ink box's right edge lands on the guide

#### Scenario: The nearer box wins, the ink box on a tie [snap_type_nearest]

- **WHEN** the two-box snap is given an ink box three pixels from a target and a dashed box one pixel from another target on the same axis, and then both boxes two pixels from a target
- **THEN** the dashed box's adjustment is applied in the first case, and the ink box's in the second
