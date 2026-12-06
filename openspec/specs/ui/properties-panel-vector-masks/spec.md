# ui/properties-panel-vector-masks Specification

## Purpose
The Properties panel's Vector Mask section: it identifies the active layer's
vector mask and offers the enable, disable, link, unlink, delete, and rasterize
actions, plus editable Density and Feather controls.

## Requirements

### Requirement: Properties vector mask section with refinement controls

When the active layer carries a vector mask, the Properties panel header SHALL
show a Mask tab; selecting it SHALL show the Mask page containing a Vector Mask
section with a name row and the actions Enable, Disable, Link, Unlink, Delete,
and Rasterize, each wired to the vector-mask bridge and each one undoable step,
plus a Density control (0-100 %) and a Feather control (0-250 px, one decimal)
that show the vector mask's stored values, preview while dragged, and record one
undo step per committed change. The Vector Mask section SHALL be absent for a
layer without a vector mask, and the existing adjustment page and layer-mask
section behavior SHALL be unchanged.

#### Scenario: A vector-masked layer shows the section [vmk_props]

- **WHEN** the active layer carries a vector mask and the header's Mask tab is
  selected
- **THEN** the Properties panel shows the Vector Mask section with the name row
  and the Enable/Disable, Link/Unlink, Delete, and Rasterize actions

#### Scenario: The section is absent without a vector mask [vmk_props_absent]

- **WHEN** the active layer has no vector mask
- **THEN** the Properties panel shows no Vector Mask section

#### Scenario: Delete clears the vector mask from the panel [vmk_props_delete]

- **WHEN** the user activates Delete in the Vector Mask section
- **THEN** the vector mask is removed from the active layer in one undo step and
  the section disappears

#### Scenario: Rasterize replaces the vector mask in the panel [vmk_props_rasterize]

- **WHEN** the user activates Rasterize in the Vector Mask section
- **THEN** the vector mask is converted to a layer mask in one undo step and the
  Vector Mask section disappears

#### Scenario: Density and Feather edit the vector mask [vmk_props_refine]

- **WHEN** the user sets Density to 50 % and Feather to 4 px in the Vector Mask section
- **THEN** the active layer's vector mask stores density 128 and feather 4, each change one undo step
