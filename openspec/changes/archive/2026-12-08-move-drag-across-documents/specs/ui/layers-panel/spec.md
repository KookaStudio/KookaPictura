## MODIFIED Requirements

### Requirement: Drag a layer into another document

A Layers-panel drag SHALL carry the document it started from. A Move-tool
drag on the canvas with no selection SHALL become such a drag of the current
layer target once the pointer reaches another document's tab or another
document's canvas — in the tab strip, a tiled layout, or a floating window —
leaving the source layers where they were. While dragging, hovering another
open document's tab SHALL make that document active, and releasing the drag on
that tab or on a canvas SHALL deep-copy the dragged layer (children, masks,
effects, and attributes included) into the document that tab or canvas shows,
and make that document active. When the dragged layer belongs to a multi-layer
selection in the source document, the release SHALL deep-copy every selected
layer whose ancestor is not also selected, each exactly once. The copies SHALL
be placed by the New Layer insertion rule relative to the destination's current
layer, SHALL keep their names and source stacking order, and SHALL all become
the selected rows with the copy of the dragged layer as the active row, or the
topmost copy when the dragged layer was not copied, all as one undoable
"Duplicate Layer" step. A Layers-panel drag's copies SHALL keep their document
positions. A Move-tool drag's copies SHALL move together: released on a canvas,
by the destination image point under the pointer minus the source image point
where the drag was pressed, so the content stays under the pointer as grabbed;
released on a tab, so the union of their content bounds is centred on the
destination canvas; and with Shift held at the release, centred in the same
way, or kept at their document positions when both documents have the same
pixel size. The source document SHALL be unchanged. A copy of the Background
SHALL be an ordinary, unlocked layer. A drop on the source document's own tab
or canvas SHALL copy nothing. A destination of a different color mode or bit
depth SHALL receive copies converted to its mode and depth (see
`color/image-mode-conversion`), except that a Bitmap, Indexed, Duotone, or
Multichannel destination of a different mode SHALL refuse the whole drop,
leaving both documents unchanged. The Layers panel SHALL NOT treat a drag from
another document as a drop on its rows or strip buttons. While a drag from
another document hovers a canvas, or a tab that brought its document forward,
and can drop there, that canvas SHALL show a white frame round its edge as the
drop zone, as CS6 does; the frame SHALL go when the drag leaves, is refused
there, or is released. A target that refuses the copy SHALL refuse the drag
as it hovers, with the status-bar reason, and a refused drop on a canvas SHALL
leave the active document unchanged.

#### Scenario: Drop a layer on another document's tab [lpr_drag_to_document]

- **WHEN** layer `Sky` is dragged from one document onto another document's tab and released
- **THEN** that document becomes active and gains a selected layer `Sky` with
  the same opacity in one undo step, and the source keeps its layers

#### Scenario: Move-tool drag from the canvas onto another document's tab

- **WHEN** the Move tool drags from one document's canvas onto another document's tab and releases
- **THEN** that document becomes active and gains a copy of every selected
  layer, or of the active layer when only it is selected, and the source layers
  have not moved

#### Scenario: Drop a layer on another document's canvas

- **WHEN** a layer is dragged from one document and released on the canvas of another, active document
- **THEN** that document gains a copy of the layer

#### Scenario: The Move tool finds a tiled or floating canvas [mdd_canvas_handoff]

- **WHEN** the Move tool drags with no selection from one document's canvas and
  the pointer reaches the canvas of another document shown in a tiled layout or
  in a floating window
- **THEN** the drag hands off to a layer drag, and over the source's own canvas
  it does not

#### Scenario: A canvas drop copies into the canvas's document [mdd_canvas_target]

- **WHEN** two documents are tiled, the first is active, and a layer drag from
  the first is released on the second document's canvas
- **THEN** the second document gains the copy and becomes active, and the first
  is unchanged

#### Scenario: A Move-tool drop lands under the pointer [mdd_drop_point]

- **WHEN** a Move-tool drag pressed at source point `(4, 4)` is released over
  destination point `(20, 12)`
- **THEN** the copy sits `(16, 8)` from its source position

#### Scenario: A Move-tool drop on a tab centres the copy [mdd_tab_centre]

- **WHEN** a Move-tool drag of a 4×4 layer at `(0, 0)` is released on the tab of a 32×32 document
- **THEN** the copy's content sits at `(14, 14)`

#### Scenario: Shift centres, or keeps the position at the same size [mdd_shift_centre]

- **WHEN** a Move-tool drag is released on a canvas with Shift held
- **THEN** the copy is centred on a destination of another pixel size, and
  keeps its document position on a destination of the same pixel size

#### Scenario: The target canvas shows a drop zone [mdd_drop_zone]

- **WHEN** a layer drag from one document hovers another document's canvas, then leaves it, then hovers it again and is released
- **THEN** that canvas shows a white frame while hovered, none after leaving, and none after the release, and the source canvas never shows one

#### Scenario: A mode mismatch converts the copy [mdd_convert_on_drop]

- **WHEN** a layer of an RGB document is released on a Grayscale document's tab
- **THEN** the Grayscale document gains a Grayscale copy of the layer in one undo step

#### Scenario: A mode mismatch refuses the drop

- **WHEN** a layer of an RGB document is released on an Indexed Color document
- **THEN** the Indexed document is unchanged and the status bar says why

#### Scenario: The destination panel ignores the foreign drag

- **WHEN** a drag from one document is released on the Layers panel rows after another document became active
- **THEN** the drop is refused and the active document is unchanged

#### Scenario: A multi-layer selection crosses in full [lpr_drag_to_document_multi]

- **WHEN** layers `Sky` and `Sea` are selected in one document, `Sky` is dragged
  onto another document's tab, and the drag is released
- **THEN** that document gains selected layers `Sky` and `Sea` in their source
  stacking order in one undo step, the copy of `Sky` is the active row, and the
  source keeps both layers
