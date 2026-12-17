# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `lpr_fx_hover` | Unchanged scenario carried by the MODIFIED requirement. | As before. | `tst_layers_effect_drag::effectRowsHighlightOnHover` |
| `lpr_fx_mouse_drag_bar` | Unchanged. | As before. | `tst_layers_effect_drag::mouseDragEffectsRowShowsBanner` |
| `lpr_fx_mouse_drag_row` | Unchanged. | As before. | `tst_layers_effect_drag::mouseDragEffectRowShowsBanner` |
| `lpr_fx_banner_alt` | Start a mouse drag on `1/@fx/dropShadow` and on `1/@fx`; change the drop action to Move, Copy, Move. | The banner window reads Move, Copy, Move with the row's name, and is gone after the drag. | `tst_layers_effect_drag::altSwapsTheBannerText` |
| `lpr_fx_banner_cursor` | Start the same drag and read its cursor for each drop action. | No cursor exceeds 64 by 64 pixels. | `tst_layers_effect_drag::dragCursorStaysHardwareSized` |
| On-screen behavior | On X11, drag an effect across the panel and the canvas, and press and release `Alt` while moving. | The banner follows the pointer, its text follows `Alt`, and drops land under the pointer. | manual: a platform drag is not observable offscreen |
