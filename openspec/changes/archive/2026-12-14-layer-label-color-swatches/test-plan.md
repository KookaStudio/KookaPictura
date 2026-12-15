# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `label_swatches` | Construct the New Layer dialog and read its `layerNewColor` combo: item texts, the separator row, and the centre pixel of each item's icon. | Items are None, separator, Red … Gray. Each colour icon's centre pixel equals `layerLabelColor(label)`. None's icon centre is not a label colour, and the separator holds no data. | `tst_fill_layer_editor::labelColorSwatches` |
| `label_swatch_value` | Select the item whose data is 6 (Violet) and read `spec()`. | `spec().color == 6`. | `tst_fill_layer_editor::labelColorSwatchValue` |
| `label_swatches_name_only` | Construct the name-and-colour variant and compare its `layerNewColor` combo with the New Layer dialog's. | The texts, data, separator position and icon centre colours are identical. | `tst_fill_layer_editor::labelColorSwatchesNameOnly` |
