# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `adjustment_gradient_ramps` | Resolve the panel IDs. Render both gradients at 16 logical pixels at 1× and 2× and compare bounds and center rows. Check catalog styling for local ramps and literal paint. | All icons resolve. Gradient fill stays square and fades to the right. Gradient Map is wide and its opacity increases smoothly to the right. Only monochrome ramps receive dark-surface inversion. | `tst_icon_assets::adjustmentsGlyphsResolve`, `tst_icon_assets::gradientAdjustmentsRemainDistinct`, `icon-comparison::self_check` |
