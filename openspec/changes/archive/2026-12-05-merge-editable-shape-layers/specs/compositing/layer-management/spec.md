## MODIFIED Requirements

### Requirement: Context-sensitive Merge Down / Merge Layers

The system SHALL provide one selection-dependent merge command bound to `Ctrl+E`.
With exactly one selected layer the command SHALL be labelled **Merge Down** and
SHALL perform Merge Down. With two or more selected layers the same command SHALL
be labelled **Merge Layers** and SHALL perform Merge Layers unless all selected layers are shape layers. The command SHALL use the separate Merge Shapes behavior for that selection. It MUST NOT perform Merge Down with multiple selected layers. With no selected layer the command SHALL be disabled
and SHALL read **Merge Layers**. The system SHALL NOT provide a separate
`Layer > Merge Down` command.

The merge SHALL validate before mutating: the merge target (the lower layer for
Merge Down, the bottommost selected layer for Merge Layers) MUST NOT be an
adjustment or fill-content layer, and Merge Down MUST have a layer directly below
the selected layer. Merge Down SHALL require exactly one selected layer and MUST
be refused when there is nothing below it. A refused merge MUST leave the
document unchanged and MUST NOT add a history state.

The raster merge commands SHALL composite the inputs in stacking order through the document
compositor over the union of their content rectangles, apply each input's mask
into the resulting alpha, and replace the inputs with one pixel node. When Merge
Down's target is itself clipped, the result SHALL keep the target's `clipping`
flag and SHALL NOT apply the target's own clipping coverage while baking, so the
real base applies its coverage exactly once when the document recomposites and
the layers above remain in the clipping run. When the target is itself the
clipping base, the result SHALL be unclipped and the clipped source SHALL be
baked with the base's coverage. Merge Layers and Merge Visible SHALL keep their
existing clip-aware scratch composite. For Merge Down the result SHALL inherit
the lower layer's name, blend mode, and opacity *(inferred)*. For Merge Layers
the result SHALL occupy the topmost selected layer's position and its blend mode
and opacity SHALL be reset to `Normal` and `255` *(inferred)*. Sibling order and
parent-group references SHALL be repaired so the result sits where the inputs
were removed. Every merge SHALL recomposite and record exactly one undo state.

The Layers panel merge entry SHALL follow the same label and enablement rules as
the Layer-menu command: `Merge Down` with one selected layer, `Merge Layers` with
two or more including a non-shape layer, Merge Shapes for multiple shape layers, and disabled when the current selection cannot merge.

#### Scenario: Merge Down composites two layers

- **WHEN** a pixel layer sits directly above another pixel layer and Merge Down
  runs
- **THEN** the two layers are replaced by one pixel layer whose pixels equal the
  compositor's composite of the pair within the compositor tolerance, whose
  alpha is the union of their nontransparent areas, and which inherits the lower
  layer's name, blend mode, and opacity

#### Scenario: Merge Layers replaces the selection at the topmost position

- **WHEN** more than one layer, including a non-shape layer, is selected and `Ctrl+E` runs
- **THEN** the selected layers are replaced by one pixel layer at the topmost
  selected position whose pixels equal their composite and whose blend mode and
  opacity are `Normal` and `255`

#### Scenario: The merge label follows a single selection

- **WHEN** exactly one layer is selected and the Layer menu is opened
- **THEN** the merge command reads `Merge Down`

#### Scenario: The merge label follows a multiple selection

- **WHEN** two or more layers, including a non-shape layer, are selected and the Layer menu is opened
- **THEN** the same merge command reads `Merge Layers` and no separate
  `Merge Down` command is shown

#### Scenario: No separate Merge Down item remains

- **WHEN** the Layer menu is opened with exactly one selected layer
- **THEN** exactly one merge item is present, labelled `Merge Down`, and no
  second `Merge Down` entry exists

#### Scenario: The merge command is disabled with no selection

- **WHEN** no layer is selected
- **THEN** the merge command is disabled and reads `Merge Layers`

#### Scenario: Ctrl+E merges down with one selected layer

- **WHEN** exactly one layer is selected and `Ctrl+E` runs
- **THEN** that layer is merged into the layer directly below it and exactly one
  history state is recorded

#### Scenario: Ctrl+E merges only the selected layers

- **WHEN** two or more layers, including a non-shape layer, are selected and `Ctrl+E` runs
- **THEN** only the selected layers are replaced by one pixel layer and exactly
  one history state is recorded

#### Scenario: A multi-selection cannot run Merge Down

- **WHEN** two or more layers, including a non-shape layer, are selected
- **THEN** the merge command performs Merge Layers, the current row is not merged
  down on its own, and no Merge Down command is dispatchable

#### Scenario: The Layers panel merge label follows the selection

- **WHEN** the Layers panel menu is opened with exactly one selected layer
- **THEN** the merge entry reads `Merge Down`, and with two or more selected
  layers including a non-shape layer the same entry reads `Merge Layers`

#### Scenario: The Layers panel merge entry is disabled when the merge cannot run

- **WHEN** the Layers panel menu is opened with only the bottom layer selected
- **THEN** the merge entry is disabled and reads `Merge Down`

#### Scenario: An adjustment target is refused

- **WHEN** the merge target (the lower layer for Merge Down, the bottommost
  selected layer for Merge Layers) is an adjustment layer and merge runs
- **THEN** the merge is refused, the document is unchanged, and no history state
  is added

#### Scenario: Merge Down needs a layer below

- **WHEN** the bottom layer of the stack is the only selected layer and Merge
  Down runs
- **THEN** the merge is refused, the document is unchanged, and no history state
  is added

#### Scenario: A merge is one undo step

- **WHEN** a merge completes and the user undoes it
- **THEN** the exact pre-merge layer tree, kinds, names, masks, and pixels are
  restored

#### Scenario: Merge Down inside a clipping run preserves the clip [merge_clipped_layer_preserves_clip]

- **WHEN** Merge Down runs on a clipped layer whose lower layer is also clipped
  to a common raster base, and separately on a clipped layer whose lower layer
  is that base
- **THEN** the whole-document composite MUST be unchanged over the sampled
  region, no pixels outside the base's coverage become visible, the result keeps
  its target's `clipping` flag in the first case and is unclipped when the target
  is the base, and every clipped layer above remains in the clipping run

## ADDED Requirements

### Requirement: Merge Shapes keeps editable contours

When at least two shape layers are selected, the Layer menu and Layers panel SHALL show **Merge Shapes** on the command bound to Ctrl+E. The command SHALL be available for visible, unlocked sibling shape layers whose path coverage can be represented together without rewriting the shape contours or absorbing an unrelated clipping relationship. It SHALL preserve the original bottom-to-front layer order, each source's editable Bézier contours and internal fill, and the topmost layer's appearance and position. The result SHALL be selected and remain a shape layer. One undo SHALL restore the source layers, their vector masks, and the document pixels.

#### Scenario: Merge Shapes from selected Layers rows [merge_shapes_editable]

- **WHEN** a user selects two overlapping shape layers in the Layers panel and invokes Merge Shapes
- **THEN** the result is one selected shape layer in the upper source's slot, with the upper appearance and both original components; selecting the front component on the canvas enables Path Operations and Subtract Front Shape removes the overlap
- **AND** undo restores the original two layers and their masks and appearance

#### Scenario: A legacy hole keeps its source winding [merge_shapes_legacy_group]

- **WHEN** two shapes with compatible rules are merged and either source contains a legacy compound with a hole
- **THEN** the hole still applies to its own source coverage and the source contours remain editable

#### Scenario: An unsupported ordered input leaves both shapes intact [merge_shapes_unsupported_order]

- **WHEN** a higher source has a path operation that would affect a lower source if evaluated together as a flat sequence
- **THEN** Merge Shapes is disabled and the source layers and history remain intact

#### Scenario: A lower ordered path preserves its own existing result [merge_shapes_lower_operation]

- **WHEN** a shape layer containing an ordered subtraction is merged with an additive shape above it
- **THEN** the lower path's editable subtraction remains intact, and the upper source adds its own area after the subtraction

#### Scenario: An eligible mixed selection uses raster merge [merge_shapes_mixed_selection]

- **WHEN** a user merges a shape layer and a raster bottom layer
- **THEN** the selected layers merge into one raster layer and other shape layers remain editable
