# imaging/liquify-filter Specification

## Purpose
The Liquify mesh and its resampling: warp, twirl, pucker, bloat, and
reconstruct.

## Requirements

### Requirement: Liquify mesh and resampling

The system SHALL implement Liquify as a `LiquifyMesh` holding an inverse displacement per node of a regular grid over the layer, plus a freeze mask, and a `Filter::Liquify { mesh }` variant applied through `pictura_filters::apply`. Resampling SHALL show, at each output pixel `p`, the source at `p + d(p)`, with edge pixels repeating past the layer. An identity mesh, and a mesh whose distortion was fully removed, SHALL leave the layer bit-identical. A mesh built for another layer size SHALL be stretched to fit, scaling its offsets with it.

#### Scenario: An identity mesh is a no-op

- **WHEN** `apply` receives `Filter::Liquify` with an identity mesh
- **THEN** every sample of the buffer is unchanged

#### Scenario: A uniform offset translates exactly

- **WHEN** every node of a mesh holds the offset `(3, 0)`
- **THEN** each output pixel equals the source pixel three columns to its right

### Requirement: Liquify distortion tools

Each brush tool SHALL distort only nodes inside the brush, most strongly at its centre. Forward Warp SHALL move pixels along the drag. Twirl SHALL rotate pixels clockwise about the brush centre, further with each Brush Rate tick, and counterclockwise with Alt. Pucker SHALL move pixels toward the centre and Bloat away from it, each reversed by Alt. Push Left SHALL move pixels left on an upward drag and right on a downward one, reversed by Alt. Mirror SHALL reflect the far side of the stroke onto the side left of it (right with Alt) and leave the far side untouched. Turbulence SHALL scramble pixels smoothly and deterministically. Reconstruct SHALL ease an existing distortion back toward none.

#### Scenario: Forward Warp follows the drag and stays inside the brush

- **WHEN** a 30 px Forward Warp brush drags 12 px to the right
- **THEN** pixels at the end of the drag read from the left, less so toward the brush edge, and nodes beyond the brush keep a zero offset

#### Scenario: Pucker and Bloat move pixels radially

- **WHEN** Pucker is held still over a point
- **THEN** pixels inside the brush move toward that point, and Bloat (or Pucker with Alt) moves them away

### Requirement: Liquify freeze mask and reconstruction

Frozen nodes SHALL take no distortion from any tool. Freeze Mask and Thaw Mask SHALL paint the mask with the brush; Mask All SHALL freeze every node, Mask None thaw every node, and Invert All swap frozen and thawed. Reconstruct with an amount SHALL scale unfrozen offsets toward zero by that percentage, so 0 is a no-op and 100 removes the unfrozen distortion; Restore All SHALL remove every distortion, frozen areas included.

#### Scenario: A frozen layer is protected and Invert All releases it

- **WHEN** Mask All is applied and a Forward Warp stroke is drawn
- **THEN** the mesh stays identity, and after Invert All the same stroke distorts it

#### Scenario: Restore All returns the original

- **WHEN** a distorted, fully frozen mesh is reconstructed at 100 and then restored
- **THEN** Reconstruct leaves the frozen offsets and Restore All leaves an identity mesh whose resample is bit-identical to the source

### Requirement: Liquify processes only an active selection's bounding rectangle

When a selection is active, the system SHALL confine the Liquify session, its
preview, and its commit to the selection's bounding rectangle intersected with
the active layer, expressed in layer coordinates. The dialog SHALL show only
that rectangle, opened at 100 % and centred on it. Every pixel outside it MUST
stay bit-identical in the preview and after the commit. A brush stroke or mesh
node outside it SHALL change nothing. The selection's shape MUST NOT restrict
processing inside the rectangle: a pixel inside it but outside a lasso or
ellipse SHALL be processed. Without a selection the whole layer SHALL be
processed. An empty selection, or one whose bounding rectangle does not
intersect the layer, SHALL refuse to open the dialog. A mesh SHALL carry its
rectangle, so a kept mesh (Load Last Mesh, Last Filter) keeps the confinement
and a mesh stretched to another layer size scales it with the mesh.

#### Scenario: A rectangular selection confines the preview and the commit [lq_selection_rect]

- **WHEN** a rectangular selection is active and a stroke is drawn outside its
  bounding rectangle
- **THEN** the preview shows only that rectangle, the stroke changes no pixel,
  and OK records no history state

#### Scenario: A stroke inside the rectangle changes only inside it [lq_selection_rect_inside]

- **WHEN** a stroke inside the bounding rectangle is committed
- **THEN** pixels inside the rectangle change and every pixel outside it is
  unchanged

#### Scenario: A non-rectangular selection uses its bounding rectangle [lq_selection_bbox]

- **WHEN** an elliptical selection is active and a stroke inside its bounding
  rectangle but outside the ellipse is committed
- **THEN** the pixels under the stroke change and every pixel outside the
  rectangle is unchanged

#### Scenario: A selection that misses the layer refuses the dialog [lq_selection_miss]

- **WHEN** the selection's bounding rectangle does not intersect the active
  layer, or the selection is empty
- **THEN** Liquify does not open and records no history state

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

### Requirement: The Blend backdrop mode mixes both pictures

With Show Backdrop on and Mode set to Blend, the Liquify preview SHALL multiply
the undistorted backdrop with the distorted layer, weighted by the backdrop's
Opacity. This approximates CS6, whose formula is unpublished; the system MUST
NOT claim it as verified parity.

#### Scenario: Blend multiplies the backdrop into the layer [lq_backdrop_blend]

- **WHEN** an opaque layer is previewed over an identical backdrop with Mode set
  to Blend
- **THEN** at Opacity 100 each pixel is the product of the two pictures, not
  their difference, and at Opacity 50 it lies halfway between the layer and that
  product
