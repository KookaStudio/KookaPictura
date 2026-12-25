# Spec Delta

## ADDED Requirements

### Requirement: Mesh loads and mask combines are undo steps

Load Mesh, each mask combine, and an accepted Reconstruct SHALL each record one
entry in the Liquify undo history when they change the mesh.

#### Scenario: A loaded mesh and a combined mask undo separately [lq_undo_workspace]

- **WHEN** a mesh file is loaded, a mask source is combined, and Ctrl+Z is
  pressed twice
- **THEN** the first undo restores the mask and the second the distortion

#### Scenario: Undo works while the document has history [lq_undo_shortcut]

- **WHEN** the document already has an undoable state, a stroke is drawn in
  Liquify, and Ctrl+Z is pressed
- **THEN** the stroke is undone, not the document's state, and after the dialog
  closes Ctrl+Z undoes in the document again
