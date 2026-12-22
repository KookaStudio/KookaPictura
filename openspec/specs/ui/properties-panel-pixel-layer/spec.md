# ui/properties-panel-pixel-layer Specification

## Purpose
The Properties panel's CC-style pixel-layer page: a content/mask header and the
Transform and Align and distribute sections that replace the read-only summary
for pixel and background layers.

## Requirements

### Requirement: Pixel-layer page and content/mask tabs

The Properties panel SHALL show a pixel or background layer with a header row
containing a picture tab, a Mask tab when the layer carries a layer mask or a
vector mask, and the layer title ("Pixel Layer" or "Background"). The picture
tab SHALL show the layer content page and the Mask tab SHALL show the mask
page; the Mask tab SHALL be absent when the layer has no mask. The content page
SHALL show the Transform and Align and distribute sections in place of the
read-only summary. A non-pixel, non-adjustment layer SHALL keep the read-only
summary and SHALL NOT show the Transform section.

#### Scenario: A pixel layer shows the content tab and title [ppl_header]

- **WHEN** a pixel layer is active in the Properties panel
- **THEN** the header shows the picture tab and "Pixel Layer", the Mask tab is
  absent, and the content page shows the Transform section

#### Scenario: The Mask tab shows the mask page [ppl_mask_tab]

- **WHEN** a pixel layer carries a mask and the header's Mask tab is selected
- **THEN** the mask controls show, and selecting the picture tab returns to the
  content page

#### Scenario: Non-pixel layers keep the summary [ppl_summary]

- **WHEN** a group layer is active in the Properties panel
- **THEN** the read-only summary shows and no Transform section is present

### Requirement: Transform section

The Transform section SHALL show the layer's width and height and X and Y
position in pixels, read from the box a Free Transform session on the layer
starts from (the layer's content box for a pixel layer, never the transparent
padding a rotation leaves in its buffer), and its angle in degrees through an
angle field and a circular angle picker. Editing width or height SHALL resize
the layer, and editing X or Y SHALL move the layer by the edited value's
difference from the shown box. Editing the angle field or dragging the picker
SHALL rotate the layer about its centre; the picker SHALL point where the
layer's top points and commit once when released. Each committed field and
picker drag SHALL record one history state. An aspect-lock toggle SHALL scale
width and height together. Mirror H and Mirror V SHALL flip the layer
horizontally and vertically in one history state each.

After a committed rotation, the angle field and picker SHALL show the angle the
panel left the layer at, and a typed angle SHALL be absolute. The reading SHALL
belong to the history state the commit created: undo past it SHALL read 0, redo
SHALL restore it, and an edit made elsewhere that changes the layer's box SHALL
read 0. A commit that records no history state SHALL record no reading.

#### Scenario: The fields read the layer geometry [ppl_transform_reads]

- **WHEN** a 20 x 10 pixel layer at (0, 0) is active
- **THEN** the Transform fields show W 20, H 10, X 0, Y 0, and Angle 0

#### Scenario: Width and height edit the layer with an aspect lock [ppl_transform_size]

- **WHEN** the user commits W 10 on a 20 x 10 layer with the aspect lock on
- **THEN** the layer becomes 10 x 5 in one "Transform" history state

#### Scenario: Position edits move the layer [ppl_transform_position]

- **WHEN** the user commits X 4 and Y 3
- **THEN** the layer's rectangle moves to (4, 3) in one "Transform" history
  state per committed field

#### Scenario: A masked layer moves by the shown box [ppl_transform_position_masked]

- **WHEN** a masked layer is active and the user commits an X seven pixels
  right of the shown X
- **THEN** the layer's content moves seven pixels right and X shows the
  committed value

#### Scenario: Angle rotates the layer [ppl_transform_angle]

- **WHEN** the user commits Angle 90 on a 20 x 10 layer
- **THEN** the layer's bounding rectangle becomes 10 x 20 about the same centre
  in one "Transform" history state

#### Scenario: A typed angle turns an off-centre layer in place [ppl_transform_angle_typed]

- **WHEN** the user types 90 and Enter into the angle box of a 20 x 10 layer at
  (60, 20)
- **THEN** the layer becomes 10 x 20 about its centre (70, 25) in one
  "Transform" history state

#### Scenario: The angle picker rotates and commits once [ppl_transform_dial]

- **WHEN** the user drags the picker to point right and releases it
- **THEN** the angle field shows 90, the layer turns about its centre, and one
  history state is recorded

#### Scenario: Sizes read the visible pixels after rotations [ppl_transform_visible]

- **WHEN** a layer has been rotated twice and its buffer holds transparent
  padding, and the user then commits a new width
- **THEN** W and X read the visible pixels' box and the visible pixels take
  the committed width

#### Scenario: The angle shows the layer's rotation [ppl_angle_readout]

- **WHEN** the user commits Angle 30 and then Angle 45, then undoes twice
- **THEN** the field and picker read 30, then 45 with the layer turned 45 in
  all, then 30, then 0

#### Scenario: Undoing a half turn reads 0 [ppl_angle_undo]

- **WHEN** the user commits Angle 180, undoes, and redoes
- **THEN** the angle reads 180, then 0, then 180

#### Scenario: A commit with no history state records no angle [ppl_angle_refused]

- **WHEN** a rotation's commit is cancelled from the progress window or
  refused by the memory gate
- **THEN** the angle reads as it did before the rotation

#### Scenario: Mirror flips the layer [ppl_transform_mirror]

- **WHEN** the user activates Mirror H or Mirror V
- **THEN** the layer is flipped in one "Flip Horizontal" or "Flip Vertical"
  history state

### Requirement: Align and distribute section

The Align and distribute section SHALL show six Align and six Distribute
buttons in the Move tool's edge order and an Align To menu with Selection and
Canvas. The buttons SHALL be enabled as the corresponding Align and Distribute
commands are for the current layer selection and Align To choice, SHALL act on
the selected layers, and the Align To menu SHALL share the Move tool's Align To
state.

#### Scenario: The buttons align and distribute the selection [ppl_align]

- **WHEN** two and then three layers are selected and the section's Align or
  Distribute button is clicked
- **THEN** the buttons enable for two and three layers respectively and record
  the named Align or Distribute history state

#### Scenario: Align To shares the Move tool state [ppl_align_to]

- **WHEN** the Align To menu is switched to Canvas and back to Selection
- **THEN** the Move tool's Align To option follows and the button enablement
  updates

### Requirement: Collapsible sections

The Transform and Align and distribute sections SHALL be collapsible disclosure
sections and SHALL start expanded.

#### Scenario: A section collapses and expands [ppl_collapse]

- **WHEN** the user clicks a section header twice
- **THEN** its content hides and then shows again

### Requirement: Compact section layout

The Transform section SHALL place W over H, X over Y beside them, and the
angle picker over an unlabelled angle box beside those, with the W/H and X/Y
value boxes left-aligned within their column, H, Y, and the angle box on one
bottom edge, and the flips below H. The Align and distribute section SHALL put
the Align and Distribute buttons on one row under muted captions, with Align To
below them. The Canvas section beneath the page SHALL put Mode and depth beside
its W and H at their natural width. Each section SHALL open with a full-width
header band.

#### Scenario: Groups share rows [ppl_layout_rows]

- **WHEN** the pixel-layer page and the Canvas section are shown
- **THEN** X/Y sit beside W/H with aligned value boxes, the angle box sits
  centred under the picker on H and Y's bottom edge, the flips sit below H,
  Distribute sits beside Align, and Mode and depth sit beside the canvas W and H

#### Scenario: Value boxes hug their labels [ppl_layout_hug]

- **WHEN** the pixel-layer page is shown wider than its fields need
- **THEN** the W and X fields keep their natural width
