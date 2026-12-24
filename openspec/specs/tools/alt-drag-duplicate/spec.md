# tools/alt-drag-duplicate Specification

## Purpose
Alt-drag duplication of whole layers, on the canvas with the Move tool and by a row drop in the Layers panel.

## Requirements

### Requirement: Alt-dropping a Layers panel row duplicates the layer

Dropping a layer or group row in the Layers panel with Alt held SHALL insert a
copy of it at the drop position, SHALL leave the original in place, SHALL make
the copy the selected layer, and SHALL record exactly one `Duplicate Layer`
history state. The copy SHALL be named as the Duplicate Layer command names it.
A Background SHALL copy to an ordinary layer. Alt SHALL be read at the drop. The
drop SHALL be refused, with no change and no history state, below a Background,
into the dragged group or its descendants, and into another container that
carries the nesting lock. A drop without Alt SHALL move the layer, and a Smart
Filter row SHALL keep reordering its chain with or without Alt.

#### Scenario: Alt-drop copies to the drop position [add_panel_copy]

- **WHEN** the bottom layer's row is dropped above the top row with Alt held
- **THEN** a copy named `<name> copy` is on top and selected, the original keeps its place, one `Duplicate Layer` state is recorded, and one undo removes the copy

#### Scenario: Alt-drop into a group [add_panel_group]

- **WHEN** a layer row is dropped into a group row with Alt held
- **THEN** the copy is the group's topmost child and the original stays outside the group

#### Scenario: A drop without Alt still moves [add_panel_move]

- **WHEN** the same row is dropped above the top row without Alt
- **THEN** the layer moves there and the layer count is unchanged

#### Scenario: Illegal copy targets are refused [add_panel_refusals]

- **WHEN** a copy is dropped below a Background, into its own group, or into another container with the nesting lock
- **THEN** the drop is refused and the document is unchanged

#### Scenario: A Background copies to an ordinary layer [add_panel_background]

- **WHEN** the Background is copied above another layer
- **THEN** the copy is an ordinary unlocked layer and the Background is unchanged

### Requirement: Alt-dragging with the Move tool duplicates every selected layer

With no pixel selection, an Alt-drag with the Move tool SHALL duplicate every
selected layer that the tool can move, and SHALL move only the copies. The
originals and the layers linked to them SHALL stay in place, and the originals'
link sets SHALL be kept. The copies SHALL be selected after the drag, and the
drag SHALL record exactly one history state. A drag without Alt SHALL move the
selected layers.

#### Scenario: A multi-selection duplicates [add_canvas_multi]

- **WHEN** two layers are selected and dragged with Alt held
- **THEN** two copies land at the drag offset and are selected, both originals keep their position, and one undo removes both copies

#### Scenario: A linked original stays put [add_canvas_linked]

- **WHEN** one of two linked layers is selected and dragged with Alt held
- **THEN** only the copy moves, and the two originals keep their position and their link

#### Scenario: A drag without Alt still moves [add_canvas_move]

- **WHEN** two selected layers are dragged without Alt
- **THEN** both layers move and no layer is added
