# compositing/clipping-masks Specification

## Purpose
Composites a clipped layer against the alpha of the layer beneath it, matching
Photoshop's clipping-group behavior.

## Requirements

### Requirement: Clipping groups composite

A clipped layer with a non-clipped sibling below it (its base) SHALL show only
where the base has content. When the base's Blend Clipped Layers as Group flag
is `true` (the default), the base with its clipped layers SHALL composite as one
group with the base's opacity and blend mode. When the flag is `false`, the base
SHALL composite with its own opacity and blend mode and each clipped member SHALL
composite with its own opacity and blend mode, still bounded by the base's
content coverage; the base's opacity and mode SHALL NOT be inherited by the
members. The base's Fill opacity and effects SHALL NOT narrow the clip; a hidden
base SHALL hide its clipped layers; a clipped layer with no base SHALL composite
unclipped.

#### Scenario: A clipping group renders as CS6 and psd-tools do

- **WHEN** the `clipping` unit tests composite a full-canvas green layer clipped to a red square, with the base at 50 % opacity, at Fill 0, hidden, with a second clipped layer, and with no base, and the `clipping_oracle` test renders a two-layer clipping group with psd-tools
- **THEN** green appears only over the square, the 50 % base fades the whole group to half strength, Fill 0 still clips, a hidden base hides the group, both clipped layers share the base, an unbased clipped layer is unclipped, a region composite matches the full one, and psd-tools agrees within 2 levels

#### Scenario: Blend Clipped off keeps the member's own blending [clip_clbl_off_mode]

- **WHEN** a clipping base has Blend Clipped Layers as Group off and a clipped member carries its own Multiply mode at 40 % opacity
- **THEN** the member composites with Multiply at 40 % and the base's own opacity does not fade it

#### Scenario: Blend Clipped off still bounds the member [clip_clbl_off_bounded]

- **WHEN** a clipped member extends past the base's content with Blend Clipped Layers as Group off
- **THEN** the member appears only where the base has content

### Requirement: Clipping membership follows stack position

A node dropped between a clipping base and its clipped layers SHALL join the
clipping mask. A clipped node dropped directly beneath a clipped layer SHALL join
that run when it has a layer below, even if the layer directly below it is not a
member; at the bottom of a container it SHALL be released. A clipped node that is
not adjacent to a clipped layer — for example, below its base with no clipped
layer above it, above a non-member, or at the bottom of its container — SHALL be
released. Moving within its own run, including
to the top or the bottom of the run, SHALL keep it clipped. Release SHALL persist:
reordering released nodes back to their former positions SHALL NOT re-clip them;
they re-join only by being dropped inside a run again.

#### Scenario: A clipped layer dragged below its base is released

- **WHEN** a clipped layer above its base is dragged below that base
- **THEN** the layer is released, the Layers panel no longer shows the clipping
  arrow or indent, and the layer composites unclipped

#### Scenario: A clipped layer dragged above a non-member is released

- **WHEN** a clipped layer is dragged above a layer that does not belong to its
  clipping mask, leaving the clipped run
- **THEN** that layer is released while the layers still in the run keep their
  clipping state

#### Scenario: A clipped layer moved into another run joins it

- **WHEN** a clipped layer from one run is dropped directly beneath a clipped
  layer of another run
- **THEN** it joins that run and stays clipped

#### Scenario: A layer dropped inside the run joins

- **WHEN** an unclipped layer is dragged between a clipping base and a clipped
  layer above it
- **THEN** that layer becomes clipped to the same base and shows the clipping
  arrow

#### Scenario: A clipped layer moved to the top of its run stays clipped

- **WHEN** a clipped layer is moved above the other clipped layers but remains in
  the same run
- **THEN** it keeps its clipping state

#### Scenario: A clipped layer moved to the bottom of its run stays clipped

- **WHEN** a clipped layer is moved directly above its base, below the other
  clipped layers
- **THEN** it keeps its clipping state

#### Scenario: Released layers do not rejoin when reordered back

- **WHEN** a base is dragged out of its run, releasing its clipped layers, and
  those layers are then reordered back above the base
- **THEN** they remain released until one is explicitly dropped inside a run

### Requirement: Reorder and removal edits never leave a baseless clip

After a move, reparent — including grouping and ungrouping — delete, Reverse,
Background conversion, or an insertion at the bottom of a container, the bottom
layer of every affected container SHALL NOT be clipped. Grouping SHALL normalize
both the new group's children and the parent container. When a clipping base
leaves its container — by
moving, deletion, conversion to Background, or ungrouping a group that is the base
— every layer that was clipped to it SHALL be released and MUST NOT silently
re-base to another layer. Deleting a clipped layer that is not a base SHALL leave
the rest of the run clipped. Reverse moves flags with their layers and MAY leave a
reversed run re-based to a non-clipped sibling; it MUST still clear a clipped
container bottom. A contiguous clipped run directly above a Background SHALL
remain clipped to the Background. These postconditions constrain the Arrange,
Reverse, Delete, and Ungroup commands defined by
`compositing/layer-management`.

#### Scenario: Deleting the base releases its run

- **WHEN** a base with one or more clipped layers above it is deleted
- **THEN** every formerly clipped layer is released and does not clip to a lower
  layer

#### Scenario: Moving the base out releases its run

- **WHEN** a base is moved away from directly below its clipped layers
- **THEN** every layer that was clipped to it is released

#### Scenario: Converting the base to Background releases its run

- **WHEN** a clipping base is converted to the Background and moves to the bottom
  of the document
- **THEN** its former clipped layers are released and the Background itself is not
  clipped

#### Scenario: Deleting a clipped layer keeps the run

- **WHEN** a clipped layer in the middle of a run is deleted
- **THEN** the layers above it remain clipped to the same base

#### Scenario: Ungrouping a base group releases its run

- **WHEN** a group that is the clipping base is ungrouped and its children are
  spliced into the parent
- **THEN** the run that was clipped to the group is released

#### Scenario: Grouping a clipped layer clears the new bottom

- **WHEN** a clipped layer is grouped into a new container where it becomes the
  bottom child
- **THEN** its clipping flag is cleared and the parent container is normalized

#### Scenario: Reverse never leaves a clip on the Background

- **WHEN** Reverse places a clipped layer directly above the Background
- **THEN** the Background itself is not clipped and the run above it remains
  clipped to it

#### Scenario: Reverse never leaves a clipped bottom layer

- **WHEN** Reverse places a clipped layer at the bottom of a container
- **THEN** that layer is released and the container's bottom layer is not clipped

#### Scenario: Reverse keeps a clip above the Background [bg_clip_reverse]

- **WHEN** Reverse would place a clipped layer directly above the Background
- **THEN** that layer remains clipped to the Background

#### Scenario: Ungrouping never leaves a clipped bottom layer

- **WHEN** ungrouping splices a clipped layer at the bottom of a container
- **THEN** that layer is released and the container's bottom layer is not clipped

#### Scenario: A new clipped layer at a container bottom is released

- **WHEN** a layer requested with clipping enabled is inserted at the bottom of a
  container
- **THEN** its clipping flag is false

### Requirement: Clipped adjustments over a soft base

A clipped non-fill adjustment layer SHALL change colour only: the clipping
group's alpha MUST be unchanged by it, and the adjustment SHALL apply at full
strength wherever the base has any coverage. Unclipped adjustments are unaffected
by this requirement.

#### Scenario: An adjustment clipped to a half-transparent base [cla_soft_base]

- **WHEN** the `clipping` unit tests composite an Invert clipped to a base of alpha 0.5, or a base behind a 50 % layer mask
- **THEN** the composite's alpha equals the base's alone and its colour is the fully inverted base colour

#### Scenario: Region composites agree [cla_region]

- **WHEN** a region of such a group is composited serially and in parallel
- **THEN** both match the same region of the full composite

### Requirement: A smart-object base clips to its rendered alpha

When a clipping base is a smart object rendered from its embedded source, the
clipped layers SHALL be confined to that source's rendered alpha, including a
transparent margin inside the base's rect. A base rendered from its raster proxy
SHALL keep clipping to the proxy's rendered alpha.

#### Scenario: A proxy-less base with a transparent margin clips [clip_smart_source_base]

- **WHEN** a full-canvas layer is clipped to a proxy-less smart-object base whose
  embedded source has a transparent margin and an opaque area
- **THEN** the clipped colour appears only inside the opaque area and not over
  the transparent margin

#### Scenario: A raster-proxy base keeps its proxy alpha [clip_smart_proxy_base]

- **WHEN** a full-canvas layer is clipped to a smart-object base that carries a
  raster proxy with a transparent margin
- **THEN** the clipped colour appears only inside the proxy's opaque area

### Requirement: A vector-mask base clips its run to the path

When a clipping base's contribution is confined by an enabled vector mask —
whether the mask is derived from `'vmsk'` or `'vsms'` — the clipped run SHALL be
confined to the base's rendered path coverage, not to the base layer's
rectangle. The base's own render and the clipping coverage SHALL both use the
same decoded path, so a shape base that renders by its outline also clips by
that outline. A `disabled` vector mask SHALL leave the base's rendered alpha
without the vector mask as the coverage; that alpha is the base's rectangle only
when the base is a fill or shape layer.

#### Scenario: A clipped layer follows a `vsms` shape base [clip_vsms_base]

- **WHEN** a full-canvas layer is clipped to a shape base whose `'vscg'` fill is
  confined by a closed-rectangle `'vsms'` mask
- **THEN** the clipped colour appears only inside the rectangle and the pixels
  outside it show the backdrop, not the clipped layer

#### Scenario: A clipped layer follows a `vmsk` shape base [clip_vmsk_base]

- **WHEN** the same clipping group's base carries the equivalent `'vmsk'` mask
  instead of `'vsms'`
- **THEN** the composite equals the `'vsms'` case

#### Scenario: A disabled vector mask leaves the base's rendered alpha [clip_vsms_disabled]

- **WHEN** the shape base's `'vsms'` mask has the disable flag set
- **THEN** the clipped layer is confined to the base's rendered alpha without the
  mask, which is the fill base's rectangle

### Requirement: Create and Release Clipping Mask over any base

Layer > Create Clipping Mask (Ctrl+Alt+G) SHALL clip each selected layer to the
layer below it as one state; a selected layer MUST NOT be the bottom of its
container or itself the Background. A Background layer SHALL be a valid clipping
base. A layer that is already clipped SHALL be left unchanged. Release Clipping
Mask SHALL free a selected clipped layer with the clipped layers above it, or a
selected base with every layer clipped to it, as one state. Alt-clicking the line
between two Layers rows SHALL clip the upper layer, or release it when clipped,
under the same base rule. A new layer requested with clipping directly above a
Background SHALL keep its clipping flag rather than be refused.

#### Scenario: Menu and Alt-click

- **WHEN** the `tst_layers_panel` test creates a clipping mask from the menu on a green fill above a red shape, releases it from the base, and Alt-clicks the line between the rows twice
- **THEN** the fill clips (one "Create Clipping Mask" state, green only over the square), releasing from the base frees it, and the Alt-clicks clip and release it again

#### Scenario: An adjustment layer clips to the layer below [adj_clip]

- **WHEN** an adjustment layer sits directly above a raster base and Create
  Clipping Mask runs from the Layer menu, the Layers row menu, or the Properties
  Clip to Layer control
- **THEN** every surface reports the same clip state, the adjustment's effect is
  confined to the base, Release Clipping Mask restores the unclipped scope, and
  Undo restores the previous clip state

#### Scenario: No eligible base disables clipping [adj_clip_no_base]

- **WHEN** the selected layer is the bottom of its container or the Background
  itself
- **THEN** Create Clipping Mask is disabled on the Layer menu, the Layers row
  menu, and the Properties Clip to Layer control, and no gesture records a
  history state

#### Scenario: The Background is a clipping base [bg_clip_base]

- **WHEN** a layer directly above a Background is selected and Create Clipping
  Mask, the Alt-click toggle, or the Properties clipping toggle runs
- **THEN** the command is enabled, the layer clips to the Background, and one
  history state is recorded

#### Scenario: A new clipped layer above the Background stays clipped [bg_clip_new]

- **WHEN** the New Layer dialog requests a clipping mask while the Background is
  the selected layer
- **THEN** the new layer is inserted above the Background with its clipping flag
  set
