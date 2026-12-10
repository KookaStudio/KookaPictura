# Design: the New Layer dialog for adjustment layers (#1810)

## Engine

`PictureView::add_adjustment` becomes a thin call to
`add_adjustment_with(kind, Option<&NewLayerOptions>)`. With options, the
built layer gets them through `apply_new_layer_options`, a pure function that
is unit-tested. An empty name keeps the catalogue title. The blend key is
decoded with `decode_blend_key`, falling back to Normal. Opacity is clamped to
0–255. The color byte is decoded with `decode_color`. The clipping flag is set
on the layer before insertion, as `add_fill_layer` does. Everything else
(permission, modal-transform block, Add Mask by Default, selection, history
label `Adjustment`) is unchanged.

The C++ entry point is a free function in the `adjustment_edit` bridge
(`add_adjustment_layer`), so the `PictureView` declaration list does not grow.

## Shell

`createAdjustmentLayer(kind, parent, showNewLayerDialog, activeView)` in
`adjustment_layer_create.{h,cpp}` is the one create helper:

- without the dialog it calls `add_adjustment(kind)` on `activeView()`;
- with it, it runs `LayerNewDialog::getContentLayer`, seeded with
  `next_layer_name(title)` (`Levels 1`, then `Levels 2`) and the name
  selected. Then it calls `add_adjustment_layer` with the spec, or
  returns false on Cancel. `getContentLayer` removes the Fill With
  Mode-Neutral Color row, which CS6 omits for fill and adjustment layers. The
  fill-layer flow uses it too.
- The dialog is parented to the main window that owns `parent`, past any
  floating panel. `runDialog` blocks only that window, and floating document
  windows stay usable. So the helper holds the view in a `QPointer`, and after
  the dialog returns it creates nothing unless `activeView()` is still that
  view.

Callers keep their own availability gates:

- `MenuRegistrar::wireLayerAdjustments` passes `true`.
- `LayersPanel::createAdjustment(kind, showDialog)` wraps
  `canCreateAdjustment` and refresh. `canCreateAdjustment` also refuses while a
  transform is pending, as the registry already locks the Layer menu then; the
  Adjustments icons were the one path without that lock. `performPanelMenuAction("adjustment:…")`
  calls it with `false`, and the panel host calls it with the Alt state.
- `AdjustmentsPanel::adjustmentRequested(kind, withDialog)` carries the Alt
  state read from `QApplication::keyboardModifiers()` at the click, as the
  Layers-panel fx and mask buttons do.
- The Adjustments panel menu rows keep `detachedAction` for label and enablement.
  They trigger the group's panel dispatch rather than `registry->dispatch`.
  `PanelGroup::runPanelPreference` forwards `adjustment:<kind>` to
  `AdjustmentsPanel::requestAdjustment(kind, true)`: a menu choice always asks.

## Control server

The 17 `layer.new.adjustment.layer.*` ids join `modal_ids()` in
`pictura-script`, next to `layer.new.layer` and `layer.new.fill.*`. Otherwise
`dispatch_command` would run the handler, enter the dialog's event loop, and
send no reply until a person closed the dialog.
