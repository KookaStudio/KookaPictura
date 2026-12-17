## ADDED Requirements

### Requirement: Effect row drag feedback

The `Effects` row and each layer-effect row SHALL highlight while the pointer is
over them; layer rows SHALL keep their current appearance. Pressing the left
button on one of these rows and moving the pointer at least the platform drag
distance SHALL start that row's effect drag. While dragging, a banner beside the
pointer SHALL name the action and the dragged row: `Move Effects` for the
`Effects` row, `Move <effect name>` (for example `Move Inner Shadow`) for an
effect row, and `Copy` in place of `Move` when `Alt` is held as the drag starts.

#### Scenario: Effect rows highlight under the pointer [lpr_fx_hover]

- **WHEN** the pointer is over a layer's `Effects` row or one of its effect rows
- **THEN** that row paints a highlight that differs from its unhovered surface, while a layer row looks the same hovered or not

#### Scenario: A mouse drag on the Effects row moves the style [lpr_fx_mouse_drag_bar]

- **WHEN** the user presses on layer A's `Effects` row, drags past the drag distance, and drops on layer B's row
- **THEN** the drag shows the banner `Move Effects` and B receives A's effects

#### Scenario: A mouse drag on an effect row names that effect [lpr_fx_mouse_drag_row]

- **WHEN** the user presses on A's `Drop Shadow` row and drags it onto layer B
- **THEN** the drag shows the banner `Move Drop Shadow` and B receives the Drop Shadow
