# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `bpb_author` | Create two bristle presets, save and read the set, and choose each. | Settings return; size and opacity only for the first; no Dual Brush entry. | `tst_extended_brush_tips::newBristleBrushKeepsItsSettings` |
| `bpb_preview` | Draw each shape at 200 px and 500 % Length in a 64 px icon. | Ink inside, none on the border. | `tst_extended_brush_tips::bristlePreviewsFitTheirIcon` |
| `bpg_order` | Move the first brush of an interleaved group, then all built-ins of a family. | The group order stays. | `tst_brush_picker_sections::movingAGroupsFirstBrushKeepsTheOrder` |
| `bpg_reserved` | Import `Recent Brushes.abr` and rename its group. | `Recent Brushes 2`, then the new name. | `tst_brush_picker_sections::aFileNamedLikeTheRecentSectionIsAGroup` |
