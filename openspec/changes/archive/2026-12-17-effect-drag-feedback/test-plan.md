# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `lpr_fx_hover` | Paint `1/@fx`, `1/@fx/dropShadow` and layer row `2` with and without `State_MouseOver`. | The two effect rows change colour when hovered; the layer row does not. | `tst_layers_effect_drag::effectRowsHighlightOnHover` |
| `lpr_fx_mouse_drag_bar` | Press on `1/@fx`, move past the drag distance, drop on row `2`. | Banner `Move Effects`; B has A's effects; A has none. | `tst_layers_effect_drag::mouseDragEffectsRowShowsBanner` |
| `lpr_fx_mouse_drag_row` | Press on `1/@fx/dropShadow`, move, drop on row `2`. | Banner `Move Drop Shadow`; B has the Drop Shadow. | `tst_layers_effect_drag::mouseDragEffectRowShowsBanner` |
| Live banner and hover on screen | With a real mouse: hover the rows, then drag one over other layers. | Rows highlight under the pointer; the banner follows the pointer below-right and reads `Move …` (`Copy …` when `Alt` is held at the start). | manual: the platform drag pixmap and real hover are not observable offscreen |
