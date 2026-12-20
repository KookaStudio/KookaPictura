# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| sw_footer_shared_icons | Inspect the New Group, New, and Delete Swatches footer buttons | Each uses the corresponding Layers asset | `tst_swatches_panel::footerUsesLayersIcons` |
| sw_context_clicked_item | Open the context menu on an unselected group and then an unselected swatch | The item becomes selected and its menu has the expected ordered commands | `tst_swatches_panel::contextMenusUseClickedItem` |
| sw_context_selection | Select multiple swatches and open the context menu on one of them, then delete | The selection survives opening and the delete action removes the selected colors | `tst_swatches_panel::contextDeletePreservesSelection` |
