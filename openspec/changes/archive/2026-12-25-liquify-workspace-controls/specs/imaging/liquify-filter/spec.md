# Spec Delta

## ADDED Requirements

### Requirement: Liquify meshes save to and load from files

In Advanced mode the dialog SHALL offer Save Mesh and Load Mesh for `.msh`
files. The file SHALL be Pictura's own versioned format; the system MUST NOT
claim to read or write Adobe's unpublished `.msh` layout. Loading SHALL replace
the distortion, scale a mesh made for another layer size to fit, and keep the
session's freeze mask and processing rectangle. A file that is not a Pictura
mesh, has a newer version, or is damaged SHALL be refused with a message naming
the reason, leaving the mesh unchanged. The reader MUST validate the header
against the file's length before allocating the mesh.

#### Scenario: A saved mesh loads with the same displacement [lq_mesh_roundtrip]

- **WHEN** a distorted mesh is saved, the distortion is removed, and the file is
  loaded over the same layer
- **THEN** the displacement field and the preview match the saved session

#### Scenario: A mesh from another layer size is scaled to fit [lq_mesh_scaled]

- **WHEN** a mesh saved from one layer size is loaded over a layer twice as large
- **THEN** its offsets are doubled and lie at the corresponding positions

#### Scenario: A foreign or damaged mesh file is refused [lq_mesh_refused]

- **WHEN** a file without Pictura's signature, with a newer version, truncated,
  with a node spacing that does not fit its layer size, or holding an impossible
  offset is loaded
- **THEN** the dialog names the reason and the mesh is unchanged

### Requirement: Liquify builds the freeze mask from existing masks

In Advanced mode Mask Options SHALL offer Replace, Add To, Subtract From,
Intersect With and Invert, each applied with a source of Selection, Layer Mask,
Transparency or Quick Mask. A selected, revealed or opaque pixel of the source
SHALL count as frozen. Replace SHALL freeze exactly the source; Add To SHALL
freeze the union; Subtract From SHALL thaw the source; Intersect With SHALL keep
only what both freeze; Invert SHALL swap frozen and thawed inside the source. A
source the document does not have SHALL be disabled.

#### Scenario: Each combine mode follows its definition [lq_mask_combine]

- **WHEN** a half-frozen mask is combined with an overlapping source in each mode
- **THEN** the frozen area is the source, union, difference, intersection, and
  symmetric difference respectively

#### Scenario: A selection freezes its shape [lq_mask_selection]

- **WHEN** an elliptical selection is active and Replace with Selection is chosen
- **THEN** the ellipse is frozen and the corners of its bounding rectangle are not

#### Scenario: Missing sources are disabled [lq_mask_sources]

- **WHEN** Liquify opens on a Background without transparency, then on a layer
  with transparency, then on that layer with a layer mask, never with a selection
  or a Quick Mask
- **THEN** each combine menu enables nothing, then Transparency, then
  Transparency and Layer Mask

### Requirement: Liquify works on the layer in Quick Mask mode

While Quick Mask mode is active, Liquify SHALL open on the active layer when that
layer is visible, unlocked, and an ordinary pixel layer, and OK SHALL distort the
layer and leave the Quick Mask unchanged. Undo and redo of that state SHALL keep
the Quick Mask.

#### Scenario: Quick Mask is a source and survives the commit [lq_quick_mask]

- **WHEN** Liquify opens in Quick Mask mode, Replace with Quick Mask is chosen, a
  stroke crosses the masked area, and OK is pressed
- **THEN** the layer changes only outside the frozen area, and the Quick Mask is
  the same after OK, undo, and redo

### Requirement: Liquify can show the document's guides

In Advanced mode View Options SHALL offer Show Guides, off by default and
disabled when the document has no guides. While on, the preview SHALL draw every
guide at its document position in the guide colour, following zoom and pan. This
option is not verified against CS6.

#### Scenario: Guides are drawn at their positions [lq_show_guides]

- **WHEN** Show Guides is turned on for a document with a vertical guide
- **THEN** the preview shows a line in the guide colour at that position, at any
  zoom, and turning it off removes the line

### Requirement: Liquify can pin the picture's edges

In Advanced mode the tool options SHALL offer Pin Edges, off by default. While
on, strokes of the distortion tools MUST leave the border pixels of the processed
rectangle bit-identical, and their effect SHALL ease in away from the border.
Turning it on SHALL NOT change distortion already made. This option is not
verified against CS6.

#### Scenario: A stroke across the border leaves it in place [lq_pin_edges]

- **WHEN** Pin Edges is on and a stroke is dragged across the layer's border
- **THEN** every border pixel is unchanged and pixels further inside move

### Requirement: Reconstruct previews its amount

While the Revert Reconstruction prompt is open, the preview SHALL show the
current amount applied to the mesh as it was when the prompt opened. OK SHALL
keep the shown result; Cancel SHALL restore the mesh.

#### Scenario: The preview follows the amount [lq_reconstruct_live]

- **WHEN** the amount is changed from 100 to 0 with the prompt still open
- **THEN** the preview goes from the original picture back to the full distortion

#### Scenario: Cancel restores the distortion [lq_reconstruct_cancel]

- **WHEN** the prompt is cancelled after previewing an amount
- **THEN** the mesh and preview are as they were and no undo step is recorded

### Requirement: Liquify canvas gestures size the brush and zoom

With a brush tool active, dragging with Alt and the right button SHALL change the
brush size, larger to the right and smaller to the left, without distorting the
picture. Holding Ctrl SHALL make the pointer a temporary Zoom tool: a click zooms
in and Ctrl+Alt+click zooms out. Releasing Ctrl SHALL return to the active tool.

#### Scenario: Alt and a right-button drag size the brush [lq_gesture_size]

- **WHEN** the pointer is dragged 20 screen pixels right at 100 % with Alt and the
  right button held
- **THEN** Size grows by 40 px and the mesh is unchanged

#### Scenario: Ctrl zooms without leaving the tool [lq_gesture_zoom]

- **WHEN** Ctrl+click and then Ctrl+Alt+click are made with Forward Warp active
- **THEN** the zoom doubles and returns, the mesh is unchanged, and Forward Warp
  is still active
