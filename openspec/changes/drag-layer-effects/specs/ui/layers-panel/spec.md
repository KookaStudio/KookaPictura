## ADDED Requirements

### Requirement: Dragging layer effects between layers

A layer-effect row and a layer's Effects bar row SHALL be drag sources. Dropping
one on any row of another layer that can carry a style SHALL move its effects to
that layer. Dropping with `Alt` held SHALL copy them and leave the source
unchanged. A dragged effect row SHALL replace the target's effect of the same
type, or its first instance when the target has several, and SHALL be added when
the target has none. A dragged Effects bar SHALL replace the target's whole
effect set. A drag SHALL NOT carry Blending Options. A move SHALL remove the
dragged effect, or every effect for the Effects bar, from the source layer.

The Background, a group, a layer with Lock All set, and the source layer's own
rows SHALL refuse the drop. A refused drop SHALL change nothing. An accepted drop
SHALL record exactly one history state, and undoing that state SHALL restore
both layers.

Dropping effects on the canvas of the same document SHALL apply the same move
or copy rules to the topmost visible layer with pixels under the drop point. A
drop where no such layer exists, or where that layer is the source, SHALL change
nothing.

#### Scenario: Dragging an effect row moves that effect [lpr_fx_drag_move]

- **WHEN** layer A has a Drop Shadow and a Stroke, and the user drags A's Drop Shadow row onto layer B's row
- **THEN** B has the Drop Shadow with A's settings, A keeps only its Stroke, and one history state is recorded

#### Scenario: Alt-dragging an effect row copies it [lpr_fx_drag_copy]

- **WHEN** the user drags A's Drop Shadow row onto layer B's row with `Alt` held
- **THEN** B has the Drop Shadow and A still has its Drop Shadow and its Stroke

#### Scenario: A dragged effect replaces the same effect type [lpr_fx_drag_replace]

- **WHEN** A and B both have a Drop Shadow with different distances, and the user drags A's Drop Shadow onto B
- **THEN** B has a single Drop Shadow with A's distance, and B's other effects are unchanged

#### Scenario: Dragging the Effects bar moves the whole style [lpr_fx_drag_bar]

- **WHEN** A has a Drop Shadow and a Stroke, B has an Outer Glow and 50% fill, and the user drags A's Effects bar onto B
- **THEN** B has exactly A's Drop Shadow and Stroke, B's fill stays 50%, and A has no effects

#### Scenario: Alt-dragging the Effects bar copies the whole style [lpr_fx_drag_bar_copy]

- **WHEN** the user drags A's Effects bar onto B with `Alt` held
- **THEN** B has exactly A's effects and A's effects are unchanged

#### Scenario: Ineligible targets refuse the drop [lpr_fx_drag_refuse]

- **WHEN** the user drags an effect onto the Background, a group, a layer with Lock All set, or another row of the source layer
- **THEN** the drop is refused, the document is unchanged, and no history state is recorded

#### Scenario: Undo restores both layers [lpr_fx_drag_undo]

- **WHEN** the user moves A's Drop Shadow onto B and then undoes once
- **THEN** A has its Drop Shadow again and B is as it was before the drag

#### Scenario: Dropping on the canvas targets the layer under the pointer [lpr_fx_drag_canvas]

- **WHEN** layer B's pixels lie under a canvas point above layer A's, and the user drags A's Drop Shadow row onto that point
- **THEN** B has the Drop Shadow, A no longer does, and one history state is recorded

#### Scenario: A canvas drop over empty or source pixels changes nothing [lpr_fx_drag_canvas_miss]

- **WHEN** the user drops an effect on a canvas point where no visible layer has pixels, or where the topmost such layer is the source
- **THEN** the document is unchanged and no history state is recorded

## MODIFIED Requirements

### Requirement: Nested effect and filter list anatomy

A layer's synthetic Smart Filters and layer-effects lists SHALL sit inside the
layer's own cell rather than in a second group cell. A layer that owns effects,
smart filters, or both SHALL expose exactly one list toggle on its right edge,
immediately left of the lock badge and right of the `fx` badge. Opening the
toggle SHALL show every synthetic group the layer owns; closing it SHALL hide
them all, group headers included. The toggle SHALL point down when the list is
closed and up when it is open. The synthetic group headers SHALL NOT carry a
disclosure, and the synthetic rows SHALL draw no `fx` thumbnail. Each nested
group header's eye SHALL start at the owning layer's image-thumbnail right
edge — the leftmost thumbnail, before any mask or vector thumbnail — and each
child row SHALL sit one indent step deeper; the row's name SHALL follow its eye
with half the normal name gap. A hidden nested row SHALL paint the eye-off glyph at 50% opacity while
keeping the eye slot as its toggle target. A synthetic list row SHALL keep a
minimum 4 px vertical padding around its content. Clicking a synthetic row
outside its eye SHALL select and highlight the owning layer, not the synthetic
row. The layer's fixed left eye cell SHALL span the layer row and its list,
keeping its 1 px right border, and the right cell SHALL span the same block; no
horizontal rule SHALL be drawn between the list rows or between the Effects and
Smart Filters groups, and the block's bottom rule SHALL close the block after
its last row. A group (folder) row SHALL keep its left nested-layers chevron,
which is independent of the list toggle. A smart-filter row SHALL remain
draggable within its own list, and the `Smart Filters` group header SHALL NOT
drag. An effect row and the `Effects` group header SHALL each start their own
drag (see Dragging layer effects between layers), never a drag of the owning
layer.

#### Scenario: One toggle controls both lists [lpr_one_list_toggle]

- **WHEN** a layer carries both layer effects and smart filters
- **THEN** its row draws exactly one right-edge list toggle, opening it shows
  both the `Effects` and `Smart Filters` groups, and closing it hides both

#### Scenario: The effects list toggle sits on the layer row [lpr_fx_list_toggle]

- **WHEN** a styled layer's effects list is shown
- **THEN** the layer row draws the single list toggle at its right edge beside
  the `fx` badge, pointing up while the list is open and down while it is
  closed, and the `Effects` header draws no disclosure

#### Scenario: The smart filters toggle sits on the layer row [lpr_sf_list_toggle]

- **WHEN** a smart object with smart filters is shown
- **THEN** its row draws the single list toggle at its right edge, pointing up
  while the list is open and down while it is closed, and the `Smart Filters`
  header draws no disclosure

#### Scenario: A closed list hides the whole group [lpr_list_closed]

- **WHEN** the list toggle is closed
- **THEN** every synthetic group header and list row the layer owns is hidden,
  and the layer row alone remains

#### Scenario: The nested rows form one cell [lpr_nested_cell]

- **WHEN** the effects or smart-filters list is open
- **THEN** the fixed left eye cell's 1 px right border and the right cell run
  through the layer row and every list row, no horizontal rule is drawn between
  the list rows or between the groups, each list row keeps its minimum vertical
  padding, and the block's bottom rule closes the block

#### Scenario: A synthetic row has no fx thumbnail [lpr_synthetic_no_thumb]

- **WHEN** a synthetic `Effects`, `Smart Filters`, effect, or filter row is
  shown
- **THEN** it draws no `fx` thumbnail and no thumbnail outline

#### Scenario: The nested eye aligns with the image thumbnail [lpr_nested_eye]

- **WHEN** a synthetic list is open on a layer that also has a mask
- **THEN** the group header's eye starts at the owning layer's image-thumbnail
  right edge (not after the mask), each child row sits one indent step deeper,
  and the row's name follows its eye with half the previous eye-to-name spacing

#### Scenario: A hidden nested row paints a faded eye [lpr_nested_hidden]

- **WHEN** a synthetic effect or filter row is hidden
- **THEN** its eye slot shows the eye-off glyph at 50% opacity and clicking the
  slot still toggles that row's visibility

#### Scenario: Clicking a synthetic row selects its layer [lpr_synthetic_click]

- **WHEN** a synthetic `Effects`, `Smart Filters`, effect, or filter row is
  clicked outside its eye
- **THEN** the owning layer becomes current and selected, and the synthetic row
  is not left highlighted

#### Scenario: A group row keeps its nested-layers chevron [lpr_group_chevron_kept]

- **WHEN** a group row with a child and a styled layer row are shown
- **THEN** the group row keeps the left nested-layers chevron, and the styled
  layer row draws the right-edge list toggle

#### Scenario: Effect rows and the Effects header drag themselves [lpr_synthetic_drag]

- **WHEN** a drag starts on a layer's `Effects` header, on one of its effect
  rows, or on a `Smart Filters` header
- **THEN** the `Effects` header drags its `/@fx` path, the effect row drags its
  own `/@fx/<effect>` path, the `Smart Filters` header starts no drag, and the
  owning layer is never the dragged row
