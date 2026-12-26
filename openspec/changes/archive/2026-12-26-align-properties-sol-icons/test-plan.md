| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| documentIcons | Open Document then pixel transforms and inspect button pixmaps | View controls, orientation and reflection use matching artwork | `tst_properties_document_pixel::documentIcons`, `tst_properties_document_pixel::pixelSectionsAndActions` |
| maskIcons | Open Masks on a pixel layer, add both masks and inspect selectors and footer | Add badges give way to existing targets and footer actions differ | `tst_adjustment_properties::maskIcons` |
| adjustmentIcons | Open Curves and compare the panel and editor commands | Header, point mode and previous preview match the catalogue | `tst_adjustment_properties::adjustmentIcons` |
| renderIcons | Render Properties variants at 16 and 20 px in two tints | Nonempty, distinct alpha shapes follow the requested colour | `tst_icon_assets::propertiesGlyphs` |
