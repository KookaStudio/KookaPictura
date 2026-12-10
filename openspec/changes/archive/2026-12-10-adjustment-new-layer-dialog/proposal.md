# Proposal: the New Layer dialog for adjustment layers (#1810)

## Why

Every adjustment-layer create path calls `add_adjustment(kind)`, which adds the
layer at once. CS6 runs the **New Layer** dialog (name, color, mode, opacity,
Use Previous Layer to Create Clipping Mask) when an adjustment is chosen from
`Layer > New Adjustment Layer` or from the Adjustments panel menu, and when an
Adjustments panel icon is Alt/Option-clicked. `docs/05-layers/adjustment-layers.md` and
`docs/02-ui-ux/panels/adjustments-panel.md` already specify the dialog for the
Layer menu. Pictura never shows it, and the Adjustments panel menu reached the
Layer-menu command, so neither route could get the dialog.

## What changes

- **Layer menu.** `Layer > New Adjustment Layer > <kind>` opens the New Layer
  dialog, seeded with the kind's layer name. OK creates the layer with the
  chosen name, color, blend mode, opacity and clipping as one history state.
  Cancel creates nothing.
- **Adjustments panel.** A plain icon click still creates the layer at once;
  an Alt/Option-click runs the same dialog flow. A panel-menu choice always
  runs the dialog, as CS6 does. The panel-menu adjustment rows stop
  dispatching the Layer-menu command and route through the panel. They keep
  the command's label and enablement.
- **Suggested name.** The dialog offers the kind's name numbered past the
  highest one in the document (`Levels 1`, `Levels 2`), selected.
- **Bridge.** A new free function `add_adjustment_layer(view, kind, name, color,
  blend, opacity, clipping)` creates the layer with those options. It shares
  the existing `add_adjustment` path: permission checks, the default mask, and
  selecting the new layer.

The Layers panel's New Fill / Adjustment footer menu is unchanged.

## Capabilities

- `imaging/adjustment-layers`: ADDED *Layer-menu adjustment creation runs the
  New Layer dialog*.
- `ui/adjustments-panel`: ADDED *Alt-click and the panel menu create
  through the New Layer dialog*.
