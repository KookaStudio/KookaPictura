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

The Transform section SHALL show the layer's width and height, X and Y position
in pixels, and Angle in degrees, read from the layer's document rectangle
(Angle 0 without a live session). Editing width or height SHALL resize the
layer, editing X or Y SHALL move it, and editing Angle SHALL rotate it; each
committed field SHALL record one history state. An aspect-lock toggle SHALL
scale width and height together. Mirror H and Mirror V SHALL flip the layer
horizontally and vertically in one history state each.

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

#### Scenario: Angle rotates the layer [ppl_transform_angle]

- **WHEN** the user commits Angle 90 on a 20 x 10 layer
- **THEN** the layer's bounding rectangle becomes 10 x 20 in one "Transform"
  history state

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
