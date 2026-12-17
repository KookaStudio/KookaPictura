# Design

`landing(target, kind, key)` decides where a dragged effect goes. It replaces
(or creates) the first instance when the type is not repeatable or the target
does not show it yet. Otherwise it appends at index `n` (the current count),
or refuses at `MAX_STYLE_INSTANCES`. An append reuses
`edit_layer_style_instances(.., "add")` to grow the list (which keeps the
`lmfx` encoding rules) and then replaces the new last instance with the dragged
one. `can_move_layer_effects` consults the same function, so hovering over a
full target shows no drop indicator.

A target whose instance list cannot be authored
(`layer_style_instance_count < 0`) falls back to replacing the first instance,
as before.
