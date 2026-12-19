## Design

The Layers panel reports `layer.blend.mode`, `layer.opacity`, `layer.fill`,
`layer.visibility`, `layer.rename`, `layer.colorLabel`, and `layer.lock` through
`LayersPanel::recordLayerAction`, which forwards to the command registry's
recording sink. `LayerRowModel` gets an action-recorder callback for inline
renames; the lock buttons, blend combo, opacity/fill commit handlers, eye
toggle, row menu color labels, and panel menu hide/link/delete-hidden/move
entries report their edits after the bridge mutation succeeds.

Each command has a replay executor in `menu_layer_ops.cpp` that resolves the
selected or active layer path and calls the same bridge mutation
(`set_layers_blend`, `commit_layers_opacity`, `commit_layers_fill`,
`set_layers_visible`, `set_layer_name_path`, `set_layers_color`,
`set_layers_lock`, `link_layers`, `move_layer_path`, `arrange_layer_run`, or
`delete_hidden_layers`).

Adjustment-layer creation gains an `AdjustmentLayerCreation` out-parameter
filled by `createAdjustmentLayer`. The Adjustments panel, Layers panel quick-add,
and Layer > New Adjustment Layer menu record a `layer.new.adjustment` (or the
menu's specific command id) step with kind/name/color/blend/opacity/clipping and
replay through `add_adjustment_layer`.

In replay mode, a recordable non-modal command with no dedicated executor falls
back to its registered handler, so simple recorded UI commands replay without a
per-command executor.
