# ui/properties-panel-masks Specification

## Purpose
The Properties panel's Mask section: it identifies the active layer's mask and
offers the enable, disable, link, unlink, delete, and apply actions.

## Requirements

### Requirement: Properties mask section with refinement controls

When the active layer carries a layer mask, the Properties panel header SHALL
show a Mask tab; selecting it SHALL show the Mask page containing a mask name
row and the actions Enable, Disable, Link, Unlink, Delete, and Apply, each wired
to the layer-mask bridge and each one undoable step, plus a Density control
(0-100 %), a Feather control (0-250 px, one decimal), and an Invert button.
Density and Feather MUST show the mask's stored values, preview while dragged,
and record one undo step per committed change; Invert MUST flip the mask pixels
in one undo step. An unmasked pixel or adjustment layer SHALL offer the Masks page with creation controls and disabled refinements.

#### Scenario: A masked layer shows the section [lmk_props]

- **WHEN** the active layer carries a mask and the header's Mask tab is selected
- **THEN** the Properties panel shows the Mask page with the mask name row and
  the Enable/Disable, Link/Unlink, Delete, and Apply actions

#### Scenario: The section is absent without a mask [lmk_props_absent]

- **WHEN** the active pixel layer has no mask
- **THEN** the Masks page shows No mask selected and disabled refinements

#### Scenario: Delete clears the mask from the panel [lmk_props_delete]

- **WHEN** the user activates Delete in the Mask section
- **THEN** the mask is removed from the active layer in one undo step and the
  mask editor closes while the Masks button remains

#### Scenario: Density and Feather edit the mask [lmk_props_refine]

- **WHEN** the user sets Density to 50 % and Feather to 4 px in the Mask section
- **THEN** the active layer's mask stores density 128 and feather 4, each change one undo step

#### Scenario: Invert flips the mask [lmk_props_invert]

- **WHEN** the user activates Invert in the Mask section
- **THEN** the mask's pixels are inverted in one undo step
