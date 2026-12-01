# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| A double-click opens Blending Options | Double-click a pixel row outside the name | Layer Style opens on Blending Options | `tst_layers_panel::layerStylePanelIntegration` |
| `lpr_blend_background_padding` | Arm the Layer from Background dialog to cancel; double-click the Background right of its name | No Layer Style dialog; the row is still the Background | `tst_layers_blending_rows::backgroundPaddingDoesNotConvert` |
| The style rows report their enablement | Open the menu on a styled row with a copied style | All four style rows enabled | `tst_layers_panel::layerStylePanelIntegration` |
| An unstyled pixel row disables Copy and Clear | Open the menu on an unstyled pixel row | Blending Options enabled, Copy/Paste/Clear disabled | `tst_layers_panel::layerStylePanelIntegration` |
| `lpr_blend_every_row` | Build pixel, group, type, shape, Smart Object, Levels adjustment, and solid fill layers; open each row's menu | Each offers an enabled Blending Options… and the three style clipboard rows | `tst_layers_blending_rows::everyKindOffersBlendingOptions`, `tst_layers_row_menu::kindTextLists` |
| `lpr_blend_adjustment_menu` | Add a Levels adjustment; choose Blending Options… from its row menu | Layer Style opens on the Blending Options page while that layer is the anchor | `tst_layers_blending_rows::adjustmentMenuOpensBlendingOptions` |
| `lpr_blend_adjustment_padding` | Double-click a Levels and a solid fill row right of the name | Layer Style opens on Blending Options; no inline editor | `tst_layers_blending_rows::adjustmentPaddingOpensBlendingOptions` |
| `lpr_blend_background_menu` | Open the Background's row menu; trigger its Blending Options… | Entry present, disabled, tooltip says locked and the menu shows tooltips on hover; Background unconverted | `tst_layers_blending_rows::backgroundEntryDisabled`, `tst_layers_row_menu::backgroundBriefMenu` |
| The row menu clears a row's style | Clear a styled row's style | Style removed, fx badge gone, one state | `tst_layers_panel::layerStylePanelIntegration` |
| Alt-clicking the fx region toggles all effects | Alt-click a styled row's fx region | Effects hide, then show | `tst_layer_style::menuCommands` |
| The Effect dimension matches styled rows | Filter by an effect | Only rows carrying it remain | `tst_layer_style::menuCommands` |
| The Effect dimension lists the effect keys | Open the Effect dimension choices | The ten effect keys | `tst_layer_style::menuCommands` |
| `lpr_adjustment_thumb_opens` | Double-click an adjustment content thumbnail | Properties shown, no Layer Style | `tst_fill_layer_editor::adjustmentThumbOpensProperties`, `tst_layers_blending_rows::adjustmentThumbnailKeepsProperties` |
| `lpr_fill_thumb_opens` | Double-click a fill content thumbnail | The fill editor opens, no Layer Style | `tst_fill_layer_editor::thumbDoubleClickOpensEditor` |
