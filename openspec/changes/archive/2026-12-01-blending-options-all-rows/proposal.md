# Proposal: Blending Options on every Layers panel row

## Why

Right-clicking an adjustment or fill layer in the Layers panel offers no
**Blending Options…** (#1679). CS6 offers it on every layer row, and a
double-click on a row's unused padding opens the same page. The current
`ui/layers-panel` contract limits the entry to pixel, group, and type rows and
leaves the Background's menu without it.

## What changes

- The row context menu offers **Blending Options…** on every non-Background row:
  pixel, group, type, shape, Smart Object, adjustment, and fill. Choosing it
  opens the Layer Style dialog on Blending Options for the clicked layer.
- A double-click on an adjustment or fill row's padding opens the same page, as
  it already does for the other kinds. The content thumbnail, name, eye, mask,
  and badges keep their own gestures.
- The Background's brief menu shows **Blending Options…** disabled, with a
  tooltip saying the Background is locked and must become a layer first.
  Nothing converts the Background or bypasses its lock; a padding double-click
  still opens the explicit Layer from Background dialog.

## Capabilities

- Modified: `ui/layers-panel` ("Layer style panel integration" is replaced by "Layer style integration on every row"; the scenario "An adjustment row omits the style rows" is retired).

## Impact

- `pictura-app` C++: the row-action table (`layers_row_actions.cpp`) and the
  Background menu (`layers_panel_menu.cpp`); new `tst_layers_blending_rows`;
  `tst_layers_row_menu` and `tst_layers_panel` expectations follow the new
  contract.

## Out of scope

- Which effects render on an adjustment layer; the dialog opens as it does for
  any styleable layer.
