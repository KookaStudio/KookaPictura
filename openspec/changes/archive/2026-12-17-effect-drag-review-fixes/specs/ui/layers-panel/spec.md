## MODIFIED Requirements

### Requirement: Dragging layer effects between layers

A layer-effect row and a layer's Effects bar row SHALL be drag sources. Dropping
one on any row of another layer that can carry a style SHALL move its effects to
that layer. Dropping with `Alt` held SHALL copy them and leave the source
unchanged. A dragged effect of a repeatable type (Drop Shadow, Inner Shadow,
Stroke, Color Overlay, Gradient Overlay) that the target already has SHALL be
added as another instance after the target's own, and the Layers panel and the
Layer Style dialog SHALL number the instances (`Stroke 1`, `Stroke 2`, ...). A
target that already has the maximum of ten instances of that type SHALL refuse
the drop. A dragged effect of any other type SHALL replace the target's effect
of that type. A dragged effect the target does not have SHALL be added. A dragged Effects bar SHALL replace the target's whole
effect set. A drag SHALL NOT carry Blending Options. A move SHALL remove the
dragged effect, or every effect for the Effects bar, from the source layer.

The Background, a group, a layer with Lock All set, and the source layer's own
rows SHALL refuse the drop. A copy that would leave the target unchanged SHALL
be refused. While an effect drag is over a row of a layer that accepts it, that
layer's own row SHALL be outlined, also when the pointer is over one of its
effect rows; a refused target SHALL show no outline. A refused drop SHALL change nothing. An accepted drop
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

- **WHEN** A and B both have an Outer Glow with different sizes, and the user drags A's Outer Glow onto B
- **THEN** B has a single Outer Glow with A's size, and B's other effects are unchanged

#### Scenario: A repeatable effect is added as another numbered instance [lpr_fx_drag_instance]

- **WHEN** A has a Stroke and the user `Alt`-drags it onto B three times
- **THEN** B has three Strokes, shown as `Stroke 1`, `Stroke 2` and `Stroke 3`, each drop recorded one history state, and A still has its Stroke

#### Scenario: A full repeatable type refuses another instance [lpr_fx_drag_full]

- **WHEN** B already has ten Drop Shadows and the user drags A's Drop Shadow onto B
- **THEN** the drop is refused and neither layer changes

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

#### Scenario: A copy that changes nothing is refused [lpr_fx_drag_same]

- **WHEN** B already has exactly A's effects and the user `Alt`-drags A's Effects bar over B and drops it
- **THEN** B shows no drop outline, the drop is refused, and no history state is recorded

#### Scenario: The outline frames the layer that receives the effects [lpr_fx_drag_outline]

- **WHEN** the user drags A's Drop Shadow over B's Outer Glow row
- **THEN** B's layer row is outlined, not its Outer Glow row

### Requirement: Effect row drag feedback

The `Effects` row and each layer-effect row SHALL highlight while the pointer is
over them; layer rows SHALL keep their current appearance. Pressing the left
button on one of these rows and moving the pointer at least the platform drag
distance SHALL start that row's effect drag. While dragging, a banner beside the
pointer SHALL name the action and the dragged row: `Move Effects` for the
`Effects` row, `Move <effect name>` (for example `Move Inner Shadow`) for an
effect row, and `Copy` in place of `Move` while the drop would copy. Pressing or releasing
`Alt` during the drag SHALL switch the banner between `Move` and `Copy` along
with the drop action where the platform lets the application place a window at
the pointer; on those platforms the banner SHALL NOT be part of the mouse cursor or
the drag image. Elsewhere (Wayland and macOS) the banner SHALL be the drag image
and SHALL keep the wording it started with. The banner SHALL NOT receive pointer
input and SHALL disappear when the drag ends.

#### Scenario: Effect rows highlight under the pointer [lpr_fx_hover]

- **WHEN** the pointer is over a layer's `Effects` row or one of its effect rows
- **THEN** that row paints a highlight that differs from its unhovered surface, while a layer row looks the same hovered or not

#### Scenario: A mouse drag on the Effects row moves the style [lpr_fx_mouse_drag_bar]

- **WHEN** the user presses on layer A's `Effects` row, drags past the drag distance, and drops on layer B's row
- **THEN** the drag shows the banner `Move Effects` and B receives A's effects

#### Scenario: A mouse drag on an effect row names that effect [lpr_fx_mouse_drag_row]

- **WHEN** the user presses on A's `Drop Shadow` row and drags it onto layer B
- **THEN** the drag shows the banner `Move Drop Shadow` and B receives the Drop Shadow

#### Scenario: Alt switches the banner to Copy [lpr_fx_banner_alt]

- **WHEN** the user drags A's `Drop Shadow` row over layer B and presses `Alt`
- **THEN** the banner changes from `Move Drop Shadow` to `Copy Drop Shadow`, and releasing `Alt` changes it back

#### Scenario: The drag cursor stays small [lpr_fx_banner_cursor]

- **WHEN** the user drags an effect row on a platform where the banner is a window at the pointer
- **THEN** the mouse cursor for every drop action, and any drag image, is at most 64 by 64 pixels
