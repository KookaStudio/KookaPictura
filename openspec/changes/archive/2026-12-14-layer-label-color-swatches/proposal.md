# Proposal: layer-label-color-swatches

## Why

Issue #1835 (point 1) asks for the Color drop-down of the New Fill Layer dialog
to look like CS6. In CS6 each label name has a colour box beside it, "None"
shows a crossed box, and a separator follows "None". Today the drop-down lists
only the names.

## What Changes

- The Color drop-down of the New Layer dialog shows a colour box beside each
  label: Red, Orange, Yellow, Green, Blue, Violet, Gray. "None" shows a crossed
  box, and a separator follows it. The New Fill Layer, New Adjustment Layer and
  New Group dialogs use this dialog. So does the name-and-colour variant used
  for Layer from Background.
- The boxes use the label colours the Layers panel paints on rows
  (`layerLabelColor`), so a label looks the same in both places.
- The stored label value is unchanged.

The blend-mode rendering half of #1835 (Fill inside the blend for the special
modes) is outside this change.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `ui/layers-panel`: adds "New Layer Color drop-down shows label swatches".

## Impact

- `crates/pictura-app/cpp/layer_new_dialog.cpp`: one shared builder for the
  Color drop-down.
- `crates/pictura-app/cpp/tests/tst_fill_layer_editor.cpp`: new test.
- No new dependencies.
